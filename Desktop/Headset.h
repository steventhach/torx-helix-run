#pragma once
#include "Render.h"
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D11
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <array>
#include <cstring>

struct Headset {
    XrInstance inst{};XrSystemId system{};XrSession session{};XrSpace space{};
    XrActionSet actions{};XrAction keys[4]{},motor{};
    bool down[4]{},running=false,focused=false,exit=false,centered=false;
    XrVector3f offset{};
    Camera listener{{lane[0],0,1.57f},{lane[0],1,1.57f},74};
    V up=Z;
    ComPtr<IDXGIAdapter> adapter;
    struct Eye {
        XrSwapchain swap{};int32_t width=0,height=0;
        std::vector<XrSwapchainImageD3D11KHR> images;
        std::vector<ComPtr<ID3D11RenderTargetView>> rt;
    } eyes[2];
    void verify(XrResult value,const char* op){
        if(XR_FAILED(value)){
            char message[512];sprintf_s(message,"OpenXR %s (%d).\nConnect Quest Link, open the active OpenXR runtime and try again.\nThe regular game works without a headset.",op,int(value));
            throw std::runtime_error(message);
        }
    }
    XrPath path(const char* s){XrPath id{};verify(xrStringToPath(inst,s,&id),"binding");return id;}
    void identify(){
        XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};
        const char* ext=XR_KHR_D3D11_ENABLE_EXTENSION_NAME;
        ci.enabledExtensionCount=1;ci.enabledExtensionNames=&ext;
        strcpy_s(ci.applicationInfo.applicationName,"TorX Helix Run");ci.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,34);
        verify(xrCreateInstance(&ci,&inst),"initialization");
        XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO};si.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
        verify(xrGetSystem(inst,&si,&system),"headset unavailable");
        PFN_xrGetD3D11GraphicsRequirementsKHR query=nullptr;
        verify(xrGetInstanceProcAddr(inst,"xrGetD3D11GraphicsRequirementsKHR",(PFN_xrVoidFunction*)&query),"D3D11 setup");
        XrGraphicsRequirementsD3D11KHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR};verify(query(inst,system,&req),"adapter selection");
        ComPtr<IDXGIFactory> f;check(CreateDXGIFactory(IID_PPV_ARGS(&f)));
        for(UINT j=0;f->EnumAdapters(j,adapter.ReleaseAndGetAddressOf())==S_OK;++j){
            DXGI_ADAPTER_DESC d{};adapter->GetDesc(&d);
            if(memcmp(&d.AdapterLuid,&req.adapterLuid,sizeof(LUID))==0)return;
        }
        throw std::runtime_error("The OpenXR graphics adapter was not found.");
    }
    void connect(Renderer& r){
        XrGraphicsBindingD3D11KHR bind{XR_TYPE_GRAPHICS_BINDING_D3D11_KHR};bind.device=r.dev.Get();
        XrSessionCreateInfo cs{XR_TYPE_SESSION_CREATE_INFO,&bind};cs.systemId=system;verify(xrCreateSession(inst,&cs,&session),"session");
        XrReferenceSpaceCreateInfo rs{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};rs.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;rs.poseInReferenceSpace.orientation.w=1;
        verify(xrCreateReferenceSpace(session,&rs,&space),"local space");
        XrActionSetCreateInfo ai{XR_TYPE_ACTION_SET_CREATE_INFO};strcpy_s(ai.actionSetName,"run");strcpy_s(ai.localizedActionSetName,"Helix Run");
        verify(xrCreateActionSet(inst,&ai,&actions),"actions");
        const char* labels[]={"jump","duck","mode","runner","pulse"};
        const char* binding[]={"/user/hand/right/input/a/click","/user/hand/right/input/b/click","/user/hand/left/input/x/click","/user/hand/left/input/y/click","/user/hand/right/output/haptic"};
        XrActionSuggestedBinding pairs[5]{};
        for(int i=0;i<5;i++){
            XrActionCreateInfo ac{XR_TYPE_ACTION_CREATE_INFO};ac.actionType=i==4?XR_ACTION_TYPE_VIBRATION_OUTPUT:XR_ACTION_TYPE_BOOLEAN_INPUT;
            strcpy_s(ac.actionName,labels[i]);strcpy_s(ac.localizedActionName,labels[i]);XrAction& a=i==4?motor:keys[i];
            verify(xrCreateAction(actions,&ac,&a),"controller actions");pairs[i]={a,path(binding[i])};
        }
        XrInteractionProfileSuggestedBinding sg{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};sg.interactionProfile=path("/interaction_profiles/oculus/touch_controller");sg.countSuggestedBindings=5;sg.suggestedBindings=pairs;
        verify(xrSuggestInteractionProfileBindings(inst,&sg),"Touch bindings");
        XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};attach.countActionSets=1;attach.actionSets=&actions;
        verify(xrAttachSessionActionSets(session,&attach),"input");
        uint32_t n=0;XrViewConfigurationView sizes[2]={{XR_TYPE_VIEW_CONFIGURATION_VIEW},{XR_TYPE_VIEW_CONFIGURATION_VIEW}};
        verify(xrEnumerateViewConfigurationViews(inst,system,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,2,&n,sizes),"stereo setup");
        if(n!=2)throw std::runtime_error("A stereo headset is required.");
        verify(xrEnumerateSwapchainFormats(session,0,&n,nullptr),"formats");std::vector<int64_t> formats(n);verify(xrEnumerateSwapchainFormats(session,n,&n,formats.data()),"format list");
        int64_t choice=0;
        for(auto fmt:{DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,DXGI_FORMAT_B8G8R8A8_UNORM_SRGB,DXGI_FORMAT_R8G8B8A8_UNORM,DXGI_FORMAT_B8G8R8A8_UNORM})
            if(std::find(formats.begin(),formats.end(),fmt)!=formats.end()){choice=fmt;break;}
        if(!choice)throw std::runtime_error("No compatible OpenXR color format.");
        for(int j=0;j<2;j++){
            Eye& e=eyes[j];auto& view=sizes[j];
            e.width=int(view.recommendedImageRectWidth*.87f)&~1;e.height=int(view.recommendedImageRectHeight*.87f)&~1;
            XrSwapchainCreateInfo sw{XR_TYPE_SWAPCHAIN_CREATE_INFO};sw.format=choice;sw.width=e.width;sw.height=e.height;sw.mipCount=sw.arraySize=sw.faceCount=sw.sampleCount=1;sw.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;
            verify(xrCreateSwapchain(session,&sw,&e.swap),"eye buffers");verify(xrEnumerateSwapchainImages(e.swap,0,&n,nullptr),"images");
            e.images.resize(n,{XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR});e.rt.resize(n);
            verify(xrEnumerateSwapchainImages(e.swap,n,&n,(XrSwapchainImageBaseHeader*)e.images.data()),"eye textures");
            for(uint32_t i=0;i<n;i++){
                D3D11_RENDER_TARGET_VIEW_DESC desc{};desc.Format=DXGI_FORMAT(choice);desc.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;
                check(r.dev->CreateRenderTargetView(e.images[i].texture,&desc,&e.rt[i]),"OpenXR target");
            }
        }
    }
    void pulse(float v){
        if(!focused||v<=0)return;
        XrHapticActionInfo h{XR_TYPE_HAPTIC_ACTION_INFO};h.action=motor;
        XrHapticVibration vib{XR_TYPE_HAPTIC_VIBRATION};vib.frequency=XR_FREQUENCY_UNSPECIFIED;vib.amplitude=v;vib.duration=v>.6f?138000000:34000000;
        xrApplyHapticFeedback(session,&h,(const XrHapticBaseHeader*)&vib);
    }
    void poll(Game& g){
        XrEventDataBuffer evt{XR_TYPE_EVENT_DATA_BUFFER};
        while(xrPollEvent(inst,&evt)==XR_SUCCESS){
            if(evt.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED){
                auto state=((XrEventDataSessionStateChanged*)&evt)->state;
                if(focused&&state!=XR_SESSION_STATE_FOCUSED&&(g.phase==Phase::Race||g.phase==Phase::Countdown))g.pause();
                focused=state==XR_SESSION_STATE_FOCUSED;
                if(state==XR_SESSION_STATE_READY){
                    XrSessionBeginInfo bi{XR_TYPE_SESSION_BEGIN_INFO};bi.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                    verify(xrBeginSession(session,&bi),"begin");running=true;
                }
                if(state==XR_SESSION_STATE_STOPPING){running=false;xrEndSession(session);}
                if(state==XR_SESSION_STATE_EXITING||state==XR_SESSION_STATE_LOSS_PENDING)exit=true;
            }else if(evt.type==XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING)exit=true;
            else if(evt.type==XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING)centered=false;
            evt={XR_TYPE_EVENT_DATA_BUFFER};
        }
        if(!focused)return;
        XrActiveActionSet set{actions,XR_NULL_PATH};
        XrActionsSyncInfo s{XR_TYPE_ACTIONS_SYNC_INFO};s.countActiveActionSets=1;s.activeActionSets=&set;
        if(xrSyncActions(session,&s)!=XR_SUCCESS)return;
        for(int k=0;k<4;k++){
            XrActionStateGetInfo info{XR_TYPE_ACTION_STATE_GET_INFO};info.action=keys[k];
            XrActionStateBoolean b{XR_TYPE_ACTION_STATE_BOOLEAN};
            if(XR_FAILED(xrGetActionStateBoolean(session,&info,&b)))continue;
            bool pushed=b.isActive&&b.currentState;
            if(down[k]==pushed)continue;down[k]=pushed;
            if(!pushed){if(k==1)g.action(Move::Duck,false);continue;}
            bool hang=g.phase==Phase::Hangar;
            if(k==0){if(hang||g.phase==Phase::Finish)g.begin();else if(g.phase==Phase::Paused)g.pause();else g.action(Move::Jump);}
            if(k==1){if(g.phase==Phase::Paused||g.phase==Phase::Finish)g.hangar();else g.action(Move::Duck);}
            if(k==2){if(hang)g.switchMode();else g.pause();}
            if(k==3){if(hang)g.select(1);else if(!g.run[0].alive())g.begin();else centered=false;}
        }
    }
    void present(Renderer& r,const Game& g){
        if(!running)return;
        XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO};XrFrameState frame{XR_TYPE_FRAME_STATE};
        verify(xrWaitFrame(session,&wi,&frame),"frame timing");
        XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO};verify(xrBeginFrame(session,&bi),"frame");
        XrViewLocateInfo li{XR_TYPE_VIEW_LOCATE_INFO};li.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;li.space=space;li.displayTime=frame.predictedDisplayTime;
        XrViewState loc{XR_TYPE_VIEW_STATE};XrView views[2]={{XR_TYPE_VIEW},{XR_TYPE_VIEW}};uint32_t n;
        XrCompositionLayerProjectionView pv[2]={{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}};
        XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};layer.space=space;layer.views=pv;layer.viewCount=2;
        auto* base=(const XrCompositionLayerBaseHeader*)&layer;
        XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};end.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;end.displayTime=li.displayTime;
        if(frame.shouldRender&&XR_SUCCEEDED(xrLocateViews(session,&li,&loc,2,&n,views))&&n==2&&(loc.viewStateFlags&XR_VIEW_STATE_ORIENTATION_VALID_BIT)){
            if(!centered){
                auto a=views[0].pose.position,b=views[1].pose.position;
                offset={(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f};centered=true;
            }
            for(int j=0;j<2;j++){
                auto& e=eyes[j];auto& pose=views[j].pose;auto& q=pose.orientation;auto& f=views[j].fov;
                uint32_t image;XrSwapchainImageAcquireInfo ai{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
                verify(xrAcquireSwapchainImage(e.swap,&ai,&image),"acquire");XrSwapchainImageWaitInfo wt{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};wt.timeout=XR_INFINITE_DURATION;
                verify(xrWaitSwapchainImage(e.swap,&wt),"image wait");
                V eye={lane[0]+pose.position.x-offset.x,offset.z-pose.position.z,1.57f+pose.position.y-offset.y};
                XMMATRIX head=XMMatrixRotationQuaternion(XMVectorSet(-q.x,-q.y,q.z,q.w));
                if(j==0){
                    XMFLOAT3 forward,sky;
                    XMStoreFloat3(&forward,head.r[2]);XMStoreFloat3(&sky,head.r[1]);
                    listener.eye=eye;listener.target=eye+V{forward.x,forward.z,forward.y};
                    up={sky.x,sky.z,sky.y};
                }
                XMMATRIX view=XMMatrixTranslation(-eye.x,-eye.z,-eye.y)*XMMatrixTranspose(head);
                float nearZ=.052f;
                XMMATRIX proj=XMMatrixPerspectiveOffCenterLH(tanf(f.angleLeft)*nearZ,tanf(f.angleRight)*nearZ,tanf(f.angleDown)*nearZ,tanf(f.angleUp)*nearZ,nearZ,93);
                r.draw(g,e.rt[image].Get(),e.width,e.height,eye,view*proj);
                XrSwapchainImageReleaseInfo ri{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};verify(xrReleaseSwapchainImage(e.swap,&ri),"release");
                pv[j].pose=pose;pv[j].fov=f;pv[j].subImage.swapchain=e.swap;pv[j].subImage.imageRect.extent={e.width,e.height};
            }
            end.layerCount=1;end.layers=&base;
        }
        verify(xrEndFrame(session,&end),"submit");
    }
    ~Headset(){
        for(auto& e:eyes){e.rt.clear();if(e.swap)xrDestroySwapchain(e.swap);}
        if(space)xrDestroySpace(space);if(session)xrDestroySession(session);if(actions)xrDestroyActionSet(actions);if(inst)xrDestroyInstance(inst);
    }
};
