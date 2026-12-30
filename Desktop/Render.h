#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <wrl/client.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include "HelixScene.h"

using namespace helix;
using namespace DirectX;
using Microsoft::WRL::ComPtr;
inline void check(HRESULT h, const char* op="Graphics initialization"){
    if(FAILED(h)){char out[512];sprintf_s(out,"%s failed (0x%08x)",op,unsigned(h));throw std::runtime_error(out);}
}
struct Resource {
    BYTE* ptr;DWORD size;
    Resource(int id){
        HRSRC r=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
        if(!r)throw std::runtime_error("Embedded content missing");
        ptr=(BYTE*)LockResource(LoadResource(nullptr,r));size=SizeofResource(nullptr,r);
    }
};
inline ComPtr<ID3DBlob> shader(const char* entry,const char* type){
    Resource src(104);ComPtr<ID3DBlob> code,log;
    HRESULT h=D3DCompile(src.ptr,src.size,"Helix.hlsl",nullptr,nullptr,entry,type,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&log);
    if(FAILED(h)&&log)throw std::runtime_error((const char*)log->GetBufferPointer());check(h);return code;
}
struct ImageData {
    UINT w,h;
    std::vector<BYTE> pixels;
    ImageData(IWICImagingFactory* f,int id){
        Resource fdata(id);ComPtr<IWICStream> s;check(f->CreateStream(&s));check(s->InitializeFromMemory(fdata.ptr,fdata.size));
        ComPtr<IWICBitmapDecoder> d;check(f->CreateDecoderFromStream(s.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&d));
        ComPtr<IWICBitmapFrameDecode> im;check(d->GetFrame(0,&im));check(im->GetSize(&w,&h));
        ComPtr<IWICFormatConverter> cv;check(f->CreateFormatConverter(&cv));check(cv->Initialize(im.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
        pixels.resize(w*h*4);check(cv->CopyPixels(nullptr,w*4,UINT(pixels.size()),pixels.data()));
    }
};
struct GpuMesh {
    ComPtr<ID3D11Buffer> vb,ib;
    UINT nv=0,ni=0,count=0;
    void buffer(ID3D11Device* device,ID3D11DeviceContext* ctx,ComPtr<ID3D11Buffer>& buf,void* data,UINT bytes,UINT& capacity,UINT kind){
        if(bytes>capacity){
            capacity=bytes+bytes/3;
            D3D11_BUFFER_DESC d{};d.ByteWidth=capacity;d.Usage=D3D11_USAGE_DYNAMIC;d.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;d.BindFlags=kind;
            check(device->CreateBuffer(&d,nullptr,buf.ReleaseAndGetAddressOf()));
        }
        D3D11_MAPPED_SUBRESOURCE tmp{};check(ctx->Map(buf.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&tmp));
        memcpy(tmp.pData,data,bytes);ctx->Unmap(buf.Get(),0);
    }
    void upload(ID3D11Device* device,ID3D11DeviceContext* ctx,Geo& g){
        count=UINT(g.indices.size());if(!count)return;
        buffer(device,ctx,vb,g.vertices.data(),g.size()*sizeof(Vert),nv,D3D11_BIND_VERTEX_BUFFER);
        buffer(device,ctx,ib,g.indices.data(),count*4,ni,D3D11_BIND_INDEX_BUFFER);
    }
    void draw(ID3D11DeviceContext* c){
        if(!count)return;
        UINT stride=sizeof(Vert),offset=0;c->IASetVertexBuffers(0,1,vb.GetAddressOf(),&stride,&offset);c->IASetIndexBuffer(ib.Get(),DXGI_FORMAT_R32_UINT,0);c->DrawIndexed(count,0,0);
    }
};
inline XMVECTOR dx(V a){return XMVectorSet(a.x,a.z,a.y,1);}
struct FrameData {XMFLOAT4X4 vp;XMFLOAT4 eye,status,bar,light;XMFLOAT4X4 sun;XMFLOAT4 lens,surge;
    XMFLOAT4 rayInfo,shockLights[4],deckFlashes[deckFlashLimit];
    Occluder blockers[54];
};
static_assert(sizeof(Occluder)==32 && sizeof(FrameData)%16==0,"Shader frame packing");
struct Renderer {
    ComPtr<ID3D11Device> dev;ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11VertexShader> geometry,screen;
    ComPtr<ID3D11PixelShader> surface,post,traceDeck;
    ComPtr<ID3D11SamplerState> sampler,clamp,comparison;
    ComPtr<ID3D11DepthStencilView> sunDepth;
    ComPtr<ID3D11ShaderResourceView> sunTexture,visibilityMap;
    ComPtr<ID3D11RenderTargetView> visibilityTarget;
    static constexpr UINT rayW=320,rayH=640;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11Buffer> frame;
    ComPtr<ID3D11ShaderResourceView> grain,hdr,racks,vault,reflection,suits[10];
    ComPtr<ID3D11RenderTargetView> reflected;
    ComPtr<ID3D11DepthStencilView> rdsv;
    ComPtr<ID3D11RenderTargetView> scene,target;
    ComPtr<ID3D11DepthStencilView> depth;
    ComPtr<ID3D11Texture2D> output;
    ComPtr<IDXGISwapChain> chain;
    HANDLE frameReady=nullptr;
    ~Renderer(){if(frameReady)CloseHandle(frameReady);}
    ComPtr<IWICImagingFactory> wic;
    UINT w=0,h=0,renderW=0,renderH=0;
    GpuMesh hall,actors;Geo moving;
    bool vr=false,closeup=false;
    float renderScale=1.f;
    bool mirrors=true,bloom=true,zoomEffects=true,rayShadows=true,antialias=true;
    LensSpring portraitZoom;
    float switchTime=0, switchSign=1;
    void updateView(Game& game,float dt,bool previewing){
        if(vr)return;
        if(previewing&&game.phase==Phase::Hangar)portraitZoom.follow(closeup?1.f:0.f,dt,10.5f);
        else portraitZoom={};
        if(switchTime>0){
            float left=switchTime-dt;
            if(switchTime>.115f&&left<=.115f)game.firstPerson=!game.firstPerson;
            switchTime=(std::max)(0.f,left);
        }
    }
    std::wstring gpu;

    void init(HWND window,UINT W,UINT H,IDXGIAdapter* adapter,bool stereo,bool software=false){
        vr=stereo;w=W;h=H;
        ComPtr<IDXGIAdapter> preferred;
        if(!adapter&&!software&&!stereo){
            ComPtr<IDXGIFactory> factory;
            if(SUCCEEDED(CreateDXGIFactory(IID_PPV_ARGS(&factory)))){
                SIZE_T memory=0;
                for(UINT i=0;;++i){
                    ComPtr<IDXGIAdapter> item;
                    if(FAILED(factory->EnumAdapters(i,&item)))break;
                    DXGI_ADAPTER_DESC desc{};
                    if(SUCCEEDED(item->GetDesc(&desc))&&desc.VendorId!=0x1414&&desc.DedicatedVideoMemory>memory){
                        preferred=item;memory=desc.DedicatedVideoMemory;
                    }
                }
                adapter=preferred.Get();
            }
        }
        D3D_FEATURE_LEVEL lv;
        auto create=[&](D3D_DRIVER_TYPE type){
            return D3D11CreateDevice(adapter,type,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&dev,&lv,&ctx);
        };
        HRESULT res=create(adapter?D3D_DRIVER_TYPE_UNKNOWN:software?D3D_DRIVER_TYPE_WARP:D3D_DRIVER_TYPE_HARDWARE);
        if(FAILED(res)&&preferred){adapter=nullptr;res=create(D3D_DRIVER_TYPE_HARDWARE);}
        if(FAILED(res)&&!adapter&&!software)res=create(D3D_DRIVER_TYPE_WARP);
        check(res,"Direct3D 11");
        { ComPtr<IDXGIDevice> dx;check(dev.As(&dx));ComPtr<IDXGIAdapter> active;check(dx->GetAdapter(&active));
          DXGI_ADAPTER_DESC desc{};check(active->GetDesc(&desc));gpu=desc.Description; }
        if(window){
            ComPtr<IDXGIDevice> dxgi;check(dev.As(&dxgi));
            ComPtr<IDXGIAdapter> a;check(dxgi->GetAdapter(&a));ComPtr<IDXGIFactory> f;check(a->GetParent(IID_PPV_ARGS(&f)));
            ComPtr<IDXGIFactory2> factory2;
            if(!vr&&SUCCEEDED(f.As(&factory2))){
                DXGI_SWAP_CHAIN_DESC1 paced{};
                paced.Width=w;paced.Height=h;paced.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
                paced.SampleDesc.Count=1;paced.BufferCount=3;paced.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
                paced.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
                paced.Flags=DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
                ComPtr<IDXGISwapChain1> swap;
                if(SUCCEEDED(factory2->CreateSwapChainForHwnd(dev.Get(),window,&paced,nullptr,nullptr,&swap))){
                    check(swap.As(&chain));
                    ComPtr<IDXGISwapChain2> pacing;
                    if(SUCCEEDED(swap.As(&pacing))&&SUCCEEDED(pacing->SetMaximumFrameLatency(2)))
                        frameReady=pacing->GetFrameLatencyWaitableObject();
                }
            }
            if(!chain){
                DXGI_SWAP_CHAIN_DESC desc{};desc.BufferCount=2;desc.BufferDesc.Width=w;desc.BufferDesc.Height=h;
                desc.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
                desc.OutputWindow=window;desc.Windowed=TRUE;desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
                check(f->CreateSwapChain(dev.Get(),&desc,&chain));
            }
            f->MakeWindowAssociation(window,DXGI_MWA_NO_ALT_ENTER);
            check(chain->GetBuffer(0,IID_PPV_ARGS(&output)));
        }else{
            D3D11_TEXTURE2D_DESC d{};d.Width=w;d.Height=h;d.MipLevels=1;d.ArraySize=1;d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc.Count=1;d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
            check(dev->CreateTexture2D(&d,nullptr,&output));
        }
        check(dev->CreateRenderTargetView(output.Get(),nullptr,&target));
        check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
        auto vs=shader("geometry","vs_5_0"),ps=shader("surface","ps_5_0"),sv=shader("screenVertex","vs_5_0"),fp=shader("finish","ps_5_0");
        check(dev->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&geometry));
        check(dev->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&surface));
        check(dev->CreateVertexShader(sv->GetBufferPointer(),sv->GetBufferSize(),nullptr,&screen));
        check(dev->CreatePixelShader(fp->GetBufferPointer(),fp->GetBufferSize(),nullptr,&post));
        D3D11_INPUT_ELEMENT_DESC fmt[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},{"COLOR",0,DXGI_FORMAT_R32G32B32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0}};
        check(dev->CreateInputLayout(fmt,3,vs->GetBufferPointer(),vs->GetBufferSize(),&layout));
        D3D11_BUFFER_DESC b{};b.ByteWidth=sizeof(FrameData);b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        check(dev->CreateBuffer(&b,nullptr,&frame));
        D3D11_RASTERIZER_DESC rd{};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;
        check(dev->CreateRasterizerState(&rd,&raster));
        D3D11_SAMPLER_DESC sd{};sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;sd.MaxLOD=D3D11_FLOAT32_MAX;
        check(dev->CreateSamplerState(&sd,&sampler));sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;check(dev->CreateSamplerState(&sd,&clamp));
        if(!vr){
            auto ray=shader("traceDeck","ps_5_0");
            check(dev->CreatePixelShader(ray->GetBufferPointer(),ray->GetBufferSize(),nullptr,&traceDeck));
            D3D11_TEXTURE2D_DESC sheet{};
            sheet.Width=rayW;sheet.Height=rayH;sheet.MipLevels=sheet.ArraySize=sheet.SampleDesc.Count=1;
            sheet.Format=DXGI_FORMAT_R8_UNORM;sheet.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
            ComPtr<ID3D11Texture2D> field;check(dev->CreateTexture2D(&sheet,nullptr,&field));
            check(dev->CreateRenderTargetView(field.Get(),nullptr,&visibilityTarget));
            check(dev->CreateShaderResourceView(field.Get(),nullptr,&visibilityMap));
            D3D11_TEXTURE2D_DESC tex{};tex.Width=tex.Height=2048;tex.ArraySize=tex.SampleDesc.Count=tex.MipLevels=1;
            tex.Format=DXGI_FORMAT_R32_TYPELESS;tex.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;
            ComPtr<ID3D11Texture2D> shadow;check(dev->CreateTexture2D(&tex,nullptr,&shadow));
            D3D11_DEPTH_STENCIL_VIEW_DESC z{};z.Format=DXGI_FORMAT_D32_FLOAT;z.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
            check(dev->CreateDepthStencilView(shadow.Get(),&z,&sunDepth));
            D3D11_SHADER_RESOURCE_VIEW_DESC view{};view.Format=DXGI_FORMAT_R32_FLOAT;view.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;view.Texture2D.MipLevels=1;
            check(dev->CreateShaderResourceView(shadow.Get(),&view,&sunTexture));
            sd.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;sd.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
            check(dev->CreateSamplerState(&sd,&comparison));
        }
        for(int id:{103,105,106,107,108,109,110,111,112,113,114,115,116}){
        ImageData img(wic.Get(),id);
        D3D11_TEXTURE2D_DESC tex{};tex.Width=img.w;tex.Height=img.h;tex.ArraySize=1;tex.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
        tex.SampleDesc.Count=1;tex.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;tex.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        ComPtr<ID3D11Texture2D> tile;check(dev->CreateTexture2D(&tex,nullptr,&tile));
        ctx->UpdateSubresource(tile.Get(),0,nullptr,img.pixels.data(),img.w*4,0);
        auto& out=id==103?grain:id==105?racks:id==106?vault:suits[id-107];
        check(dev->CreateShaderResourceView(tile.Get(),nullptr,&out));ctx->GenerateMips(out.Get());}
        Geo env;env.lite=moving.lite=vr;buildHall(env,!vr);hall.upload(dev.Get(),ctx.Get(),env);
    }
    void resize(UINT width,UINT height){
        if(width==renderW&&height==renderH)return;
        renderW=width;renderH=height;
        D3D11_TEXTURE2D_DESC d{};d.Width=width;d.Height=height;d.ArraySize=1;d.MipLevels=vr?1:0;d.SampleDesc.Count=1;d.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
        d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;d.MiscFlags=vr?0:D3D11_RESOURCE_MISC_GENERATE_MIPS;
        ComPtr<ID3D11Texture2D> tmp;check(dev->CreateTexture2D(&d,nullptr,&tmp));
        check(dev->CreateRenderTargetView(tmp.Get(),nullptr,scene.ReleaseAndGetAddressOf()));
        check(dev->CreateShaderResourceView(tmp.Get(),nullptr,hdr.ReleaseAndGetAddressOf()));
        d.Width=width*2/5;d.Height=height*2/5;
        check(dev->CreateTexture2D(&d,nullptr,tmp.ReleaseAndGetAddressOf()));
        check(dev->CreateRenderTargetView(tmp.Get(),nullptr,reflected.ReleaseAndGetAddressOf()));
        check(dev->CreateShaderResourceView(tmp.Get(),nullptr,reflection.ReleaseAndGetAddressOf()));
        d.MipLevels=1;d.MiscFlags=0;
        d.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        check(dev->CreateTexture2D(&d,nullptr,tmp.ReleaseAndGetAddressOf()));
        check(dev->CreateDepthStencilView(tmp.Get(),nullptr,rdsv.ReleaseAndGetAddressOf()));
        d.Width=width;d.Height=height;d.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        check(dev->CreateTexture2D(&d,nullptr,tmp.ReleaseAndGetAddressOf()));
        check(dev->CreateDepthStencilView(tmp.Get(),nullptr,depth.ReleaseAndGetAddressOf()));
    }
    void upload(const Game& g){moving.portrait=portraitZoom.value>.08f&&g.phase==Phase::Hangar&&!vr;dynamicScene(moving,g,vr);actors.upload(dev.Get(),ctx.Get(),moving);}
    void draw(const Game& g,ID3D11RenderTargetView* destination,UINT width,UINT height,V eye,XMMATRIX matrix){
        resize(width,height);
        FrameData b{};XMStoreFloat4x4(&b.vp,matrix);b.eye={eye.x,eye.y,eye.z,0};
        D3D11_RENDER_TARGET_VIEW_DESC info{};destination->GetDesc(&info);
        b.status={float(std::fmod(g.viewDistance(vr),2500.)),vr?0.f:g.run[0].electricHit?-g.run[0].shock(g.now)*(1-ease(float(g.now-g.run[0].struck)/.38f)):1-ease(float((g.now-g.run[0].struck)*2.9)),float(g.clock),vr?1.f:0.f};
        if(zoomEffects&&!vr){
            b.surge={g.surge(),float(std::fmod(g.clock,360.)),0,0};
            bool menu=g.phase==Phase::Hangar;
            float shutter=menu?0.f:ease(1-std::abs(switchTime/.115f-1));
            float zoom=menu?std::tanh(portraitZoom.velocity*.32f):g.zoomSpeed();
            b.lens={mix(zoom,switchSign,shutter),shutter,menu?.666f:.50f,menu?.50f:.53f};
        }
        if(!vr){
            b.rayInfo={rayShadows?1.f:0.f,float(moving.shadows.rods),antialias?1.f:0.f,float(std::fmod(g.now,60.))};
            for(int i=0;i<moving.deckFlashCount;++i){
                const auto& f=moving.deckFlashes[i];
                b.deckFlashes[i]={f.position.x,f.position.y,f.position.z,f.energy};
            }
            if(rayShadows)memcpy(b.blockers,moving.shadows.shape,sizeof(b.blockers));
            for(int i=0;i<g.count();i++){
                const Runner& r=g.run[i];
                float energy=r.shock(g.now);
                if(energy<=0)continue;
                float age=float(g.now-r.struck);
                float path=ease(age/.27f);
                float h=mix(.31f,1.34f,r.hitLow?path:1-path)+.61f*r.air(g.now);
                V pos=deck(g.originShift()-r.setback(g.now),lane[i],h);
                b.shockLights[i]={pos.x,pos.y,pos.z,energy*(.86f+.14f*std::sin(36*age))};
            }
        }
        const Rod& rod=g.target();bool low=rod.needs==Move::Jump;V c=low?amber:pink;
        c=c+V{.07f,.91f,3.12f}*g.charge(rod);
        b.bar={float(rod.mark-g.viewDistance(vr)),low?.285f:1.273f,1.f/width,1.f/height};b.light={c.x,c.y,c.z,(info.Format==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB||info.Format==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB)?1.f:0.f};
        if(!bloom||renderScale<.99f)b.light.w=-1;
        ctx->UpdateSubresource(frame.Get(),0,nullptr,&b,0,0);
        ctx->VSSetConstantBuffers(0,1,frame.GetAddressOf());ctx->PSSetConstantBuffers(0,1,frame.GetAddressOf());
        D3D11_VIEWPORT port={0,0,float(width),float(height),0,1};
        ctx->RSSetState(raster.Get());
        if(!vr&&rayShadows){
            D3D11_VIEWPORT rayPort={0,0,float(rayW),float(rayH),0,1};
            ctx->RSSetViewports(1,&rayPort);
            ctx->OMSetRenderTargets(1,visibilityTarget.GetAddressOf(),nullptr);
            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            ctx->IASetInputLayout(nullptr);ctx->VSSetShader(screen.Get(),nullptr,0);
            ctx->PSSetShader(traceDeck.Get(),nullptr,0);ctx->Draw(3,0);
            ctx->OMSetRenderTargets(0,nullptr,nullptr);
            ctx->PSSetShaderResources(15,1,visibilityMap.GetAddressOf());
            ctx->PSSetSamplers(2,1,clamp.GetAddressOf());
        }
        ctx->RSSetViewports(1,&port);
        float bg[]={.013f,.037f,.064f,1};ctx->ClearRenderTargetView(scene.Get(),bg);ctx->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,1,0);
        ctx->OMSetRenderTargets(1,scene.GetAddressOf(),depth.Get());
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);ctx->IASetInputLayout(layout.Get());
        ctx->VSSetShader(geometry.Get(),nullptr,0);ctx->PSSetShader(surface.Get(),nullptr,0);
        ctx->PSSetShaderResources(0,1,grain.GetAddressOf());ctx->PSSetSamplers(0,1,sampler.GetAddressOf());ctx->PSSetSamplers(2,1,clamp.GetAddressOf());
        for(int i=0;i<10;++i)ctx->PSSetShaderResources(4+i,1,suits[i].GetAddressOf());
        ctx->PSSetShaderResources(1,1,racks.GetAddressOf());ctx->PSSetShaderResources(2,1,vault.GetAddressOf());
        if(!vr){
            // Fit the light frustum tightly around the face during a close-up.
            V anchor=moving.portrait?moving.focus:V{0,1,1};
            float extent=moving.portrait?mix(7.f,1.28f,ease(portraitZoom.value)):14.f;
            XMMATRIX sunView=XMMatrixLookAtLH(dx(anchor+V{4,3,9}),dx(anchor),dx(Y));
            XMStoreFloat4x4(&b.sun,sunView*XMMatrixOrthographicLH(extent,extent,.1f,23.f));
            b.vp=b.sun;ctx->UpdateSubresource(frame.Get(),0,nullptr,&b,0,0);
            D3D11_VIEWPORT shadowPort={0,0,2048,2048,0,1};
            ctx->ClearDepthStencilView(sunDepth.Get(),D3D11_CLEAR_DEPTH,1,0);
            ctx->RSSetViewports(1,&shadowPort);ctx->OMSetRenderTargets(0,nullptr,sunDepth.Get());
            ctx->PSSetShader(nullptr,nullptr,0);actors.draw(ctx.Get());
            ctx->PSSetShader(surface.Get(),nullptr,0);
            ctx->RSSetViewports(1,&port);ctx->OMSetRenderTargets(1,scene.GetAddressOf(),depth.Get());
            ctx->PSSetShaderResources(14,1,sunTexture.GetAddressOf());ctx->PSSetSamplers(1,1,comparison.GetAddressOf());
            XMStoreFloat4x4(&b.vp,matrix);ctx->UpdateSubresource(frame.Get(),0,nullptr,&b,0,0);
        }
        if(!vr&&mirrors){
            D3D11_VIEWPORT halfPort={0,0,float(width*2/5),float(height*2/5),0,1};
            ctx->RSSetViewports(1,&halfPort);
            ctx->ClearRenderTargetView(reflected.Get(),bg);ctx->ClearDepthStencilView(rdsv.Get(),D3D11_CLEAR_DEPTH,1,0);
            ctx->OMSetRenderTargets(1,reflected.GetAddressOf(),rdsv.Get());
            b.eye.w=1;ctx->UpdateSubresource(frame.Get(),0,nullptr,&b,0,0);
            actors.draw(ctx.Get());hall.draw(ctx.Get());
            b.eye.w=0;ctx->UpdateSubresource(frame.Get(),0,nullptr,&b,0,0);
            ctx->RSSetViewports(1,&port);ctx->OMSetRenderTargets(1,scene.GetAddressOf(),depth.Get());
            ctx->GenerateMips(reflection.Get());
            ctx->PSSetShaderResources(3,1,reflection.GetAddressOf());
        }
        actors.draw(ctx.Get());hall.draw(ctx.Get());
        ctx->OMSetRenderTargets(1,&destination,nullptr);
        if(!vr){
            if(bloom&&renderScale>=.99f)ctx->GenerateMips(hdr.Get());
            D3D11_VIEWPORT outputViewport={0,0,float(w),float(h),0,1};
            ctx->RSSetViewports(1,&outputViewport);
        }
        ctx->IASetInputLayout(nullptr);ctx->VSSetShader(screen.Get(),nullptr,0);ctx->PSSetShader(post.Get(),nullptr,0);
        ctx->PSSetShaderResources(0,1,hdr.GetAddressOf());ctx->PSSetSamplers(0,1,clamp.GetAddressOf());ctx->Draw(3,0);
        ID3D11ShaderResourceView* none=nullptr;ctx->PSSetShaderResources(0,1,&none);ctx->PSSetShaderResources(3,1,&none);ctx->PSSetShaderResources(14,1,&none);ctx->PSSetShaderResources(15,1,&none);ctx->OMSetRenderTargets(0,nullptr,nullptr);
    }
    // Independent slow-motion preview. No simulation, scoring or AI state is mutated.
    void preview(const Game& menu){
        Game demo;
        demo.mode=Mode::Solo;demo.select(menu.chosen);
        demo.now=menu.clock*.57;demo.clock=demo.now;demo.distance=demo.now*6.6;
        double beat=std::fmod(demo.now,4.5);
        if(beat>=2.9)demo.run[0].act(Move::Duck,demo.now-beat+2.9);
        else if(beat>=1.1)demo.run[0].act(Move::Jump,demo.now-beat+1.1);
        demo.gates[0].mark=demo.distance+14;
        upload(demo);
        float angle=.81f*std::sin(float(menu.clock*.56));
        V axis={std::sin(angle),std::cos(angle),0};
        V pivot={lane[0],0,1.071f+.315f*demo.run[0].air(demo.now)-.257f*demo.run[0].low(demo.now)};
        float z=sat(portraitZoom.value);
        pivot=pivot+(moving.focus-Z*.063f-pivot)*z;
        float az=mix(angle,.43f*std::sin(float(menu.clock*.68)),z);
        axis={std::sin(az),std::cos(az),0};
        V eye=pivot+axis*(3.06f*std::pow(1.31f/3.06f,z))+Z*mix(.089f,.052f,z);
        V aim=pivot;
        auto view=XMMatrixLookAtLH(dx(eye),dx(aim),XMVectorSet(0,1,0,0));
        auto projection=XMMatrixPerspectiveFovLH(XMConvertToRadians(mix(47.f,26.4f,z)),float(w)/h,.035f,93.f);
        projection.r[2]=XMVectorSetX(projection.r[2],.332f);
        draw(demo,target.Get(),UINT(w*renderScale),UINT(h*renderScale),eye,view*projection);
    }
    void flat(const Game& g){
        Camera cam=camera(g,vr);
        XMMATRIX view=XMMatrixLookAtLH(dx(cam.eye),dx(cam.target),XMVectorSet(0,1,0,0));
        draw(g,target.Get(),UINT(w*renderScale),UINT(h*renderScale),cam.eye,view*XMMatrixPerspectiveFovLH(XMConvertToRadians(cam.vfov),float(w)/h,.035f,93.f));
    }
    void save(const wchar_t* path){
        D3D11_TEXTURE2D_DESC d{};output->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;
        ComPtr<ID3D11Texture2D> tmp;check(dev->CreateTexture2D(&d,nullptr,&tmp));ctx->CopyResource(tmp.Get(),output.Get());
        D3D11_MAPPED_SUBRESOURCE map{};check(ctx->Map(tmp.Get(),0,D3D11_MAP_READ,0,&map));
        ComPtr<IWICStream> s;check(wic->CreateStream(&s));check(s->InitializeFromFilename(path,GENERIC_WRITE));
        ComPtr<IWICBitmapEncoder> e;check(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&e));check(e->Initialize(s.Get(),WICBitmapEncoderNoCache));
        ComPtr<IWICBitmapFrameEncode> f;check(e->CreateNewFrame(&f,nullptr));check(f->Initialize(nullptr));check(f->SetSize(w,h));WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;check(f->SetPixelFormat(&format));
        check(f->WritePixels(h,map.RowPitch,map.RowPitch*h,(BYTE*)map.pData));ctx->Unmap(tmp.Get(),0);
        check(f->Commit());check(e->Commit());
    }
};
