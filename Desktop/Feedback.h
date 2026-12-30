#pragma once
#include "Render.h"
#include "HelixSound.h"
#include <xinput.h>
#include <xaudio2.h>
#include <xapofx.h>
#include <x3daudio.h>
#include "Music.h"
struct Feedback {
    IXAudio2* device=nullptr;IXAudio2MasteringVoice* output=nullptr;
    IXAudio2SourceVoice* voice[40]{};
    XAUDIO2_BUFFER bank[clipCount]{};
    IXAudio2SourceVoice* beds[musicLoop-hallLoop]{};
    IXAudio2SourceVoice* musicVoice=nullptr;
    MusicDecoder music;
    static constexpr int musicFrames=4096, musicSlots=4;
    int16_t streamed[musicSlots][musicFrames*2]{};
    unsigned nextMusicSlot=0;
    bool musicRunning=false;
    SoundStage mixBus;
    X3DAUDIO_HANDLE spatial{};
    DWORD channels=0;int cursor=0;
    float left=0;
    bool vibrating=false;
    void init(){
        for(int k=0;k<clipCount;k++){
            if(k==musicLoop)continue;
            Resource data(201+k);
            // All embedded files use the canonical 44 byte PCM header.
            DWORD bytes=0,hz=0;
            if(data.size<44)throw std::runtime_error("Short audio resource");
            memcpy(&bytes,data.ptr+40,4);memcpy(&hz,data.ptr+24,4);
            bool bed=k>=hallLoop&&k<musicLoop;
            if(memcmp(data.ptr+36,"data",4)||bytes!=data.size-44||hz!=rate||data.ptr[22]!=(bed?2:1)||data.ptr[34]!=16)
                throw std::runtime_error("Invalid game audio format");
            auto& buf=bank[k];buf.AudioBytes=bytes;buf.pAudioData=data.ptr+44;
            if(bed)buf.LoopCount=XAUDIO2_LOOP_INFINITE;else buf.Flags=XAUDIO2_END_OF_STREAM;
        }
        if(FAILED(XAudio2Create(&device)))return;
        if(FAILED(device->CreateMasteringVoice(&output)))return;
        DWORD mask=0;if(FAILED(output->GetChannelMask(&mask)))return;
        XAUDIO2_VOICE_DETAILS info{};output->GetVoiceDetails(&info);channels=info.InputChannels;
        if(!channels||channels>32||FAILED(X3DAudioInitialize(mask,X3DAUDIO_SPEED_OF_SOUND,spatial)))return;
        ComPtr<IUnknown> fx;
        if(SUCCEEDED(CreateFX(CLSID_FXMasteringLimiter,fx.GetAddressOf()))){
            XAUDIO2_EFFECT_DESCRIPTOR item{fx.Get(),TRUE,channels};
            XAUDIO2_EFFECT_CHAIN chain{1,&item};output->SetEffectChain(&chain);
        }
        WAVEFORMATEX stereo={WAVE_FORMAT_PCM,2,rate,rate*4,4,16,0};
        for(int i=0;i<musicLoop-hallLoop;i++)if(SUCCEEDED(device->CreateSourceVoice(&beds[i],&stereo))){
            beds[i]->SetVolume(0);beds[i]->SubmitSourceBuffer(&bank[hallLoop+i]);beds[i]->Start();
        }
        Resource song(201+musicLoop);
        DWORD songRate=music.open(song.ptr,static_cast<int>(song.size));
        if(songRate){
            WAVEFORMATEX format={WAVE_FORMAT_PCM,2,songRate,songRate*4,4,16,0};
            device->CreateSourceVoice(&musicVoice,&format);
        }
        WAVEFORMATEX fmt={WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
        for(auto& v:voice)device->CreateSourceVoice(&v,&fmt);
    }
    void musicTick(bool enabled,float gain){
        if(!musicVoice)return;
        if(!enabled){
            if(musicRunning)musicVoice->Stop();
            musicRunning=false;
            return;
        }
        XAUDIO2_VOICE_STATE state{};
        musicVoice->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
        for(unsigned queued=state.BuffersQueued;queued<musicSlots;++queued){
            auto* block=streamed[nextMusicSlot];
            int frames=music.read(block,musicFrames);
            if(frames!=musicFrames)break;
            XAUDIO2_BUFFER buffer{};
            buffer.pAudioData=reinterpret_cast<const BYTE*>(block);
            buffer.AudioBytes=sizeof(streamed[0]);
            if(FAILED(musicVoice->SubmitSourceBuffer(&buffer)))break;
            nextMusicSlot=(nextMusicSlot+1)%musicSlots;
        }
        musicVoice->SetVolume(gain);
        if(!musicRunning)musicRunning=SUCCEEDED(musicVoice->Start());
    }
    void pulse(float strength){
        XINPUT_VIBRATION force{WORD(54000*strength),WORD(32000*strength)};
        XInputSetState(0,&force);left=strength>.55f?.14f:.04f;vibrating=strength>0;
    }
    void advance(float dt){left-=dt;if(vibrating&&left<=0)pulse(0);}
    void play(Shot event,const Game& g,bool vr,const Camera& headsetListener,V headsetTop){
        auto* v=voice[cursor];cursor=(cursor+1)%40;if(!v)return;
        Camera cam=vr?headsetListener:camera(g);V dir=(cam.target-cam.eye).unit(),p=origin(event,g,vr);if(event.centered)p=cam.eye+dir;
        V side=dir.cross(Z).unit(),top=vr?headsetTop:side.cross(dir);
        X3DAUDIO_LISTENER listener{};listener.OrientFront={dir.x,dir.z,dir.y};listener.OrientTop={top.x,top.z,top.y};listener.Position={cam.eye.x,cam.eye.z,cam.eye.y};
        X3DAUDIO_EMITTER source{};source.Position={p.x,p.z,p.y};source.ChannelCount=1;source.CurveDistanceScaler=vr||g.firstPerson?3.8f:13.f;
        source.OrientFront={0,0,1};source.OrientTop={0,1,0};
        float matrix[32]{};X3DAUDIO_DSP_SETTINGS opts{};opts.SrcChannelCount=1;opts.DstChannelCount=channels;opts.pMatrixCoefficients=matrix;
        X3DAudioCalculate(spatial,&listener,&source,X3DAUDIO_CALCULATE_MATRIX,&opts);
        v->Stop();v->FlushSourceBuffers();v->SetOutputMatrix(output,1,channels,matrix);
        v->SetVolume(event.gain);v->SetFrequencyRatio(event.pitch);
        if(SUCCEEDED(v->SubmitSourceBuffer(&bank[event.clip])))v->Start();
    }
    void update(const Game& g,float dt,bool vr,const Camera& cam,V top,float zoom){
        mixBus.frame(g,dt,vr?0:zoom);
        if(output)output->SetVolume(g.sounds&&g.phase!=Phase::Paused?.93f:0);
        if(beds[0])beds[0]->SetVolume(mixBus.hall);
        if(beds[1]){beds[1]->SetVolume(mixBus.air);beds[1]->SetFrequencyRatio(mixBus.rateAir);}
        bool musicEnabled=g.sounds&&g.music&&g.phase!=Phase::Paused&&mixBus.song>.0001f;
        musicTick(musicEnabled,mixBus.song);
        for(int i=0;i<mixBus.count;i++)play(mixBus.shots[i],g,vr,cam,top);
    }
    ~Feedback(){
        if(vibrating)pulse(0);
        if(musicVoice)musicVoice->DestroyVoice();
        for(auto* v:beds)if(v)v->DestroyVoice();
        for(auto* v:voice)if(v)v->DestroyVoice();
        if(output)output->DestroyVoice();
        if(device)device->Release();
    }
};
