#pragma once
#include <cstdint>
#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_STDIO
#include "External/stb/stb_vorbis.c"
#undef STB_VORBIS_NO_STDIO
#undef STB_VORBIS_HEADER_ONLY

class MusicDecoder {
    stb_vorbis* stream = nullptr;
public:
    MusicDecoder() = default;
    MusicDecoder(const MusicDecoder&) = delete;
    MusicDecoder& operator=(const MusicDecoder&) = delete;
    ~MusicDecoder(){ if(stream)stb_vorbis_close(stream); }
    unsigned open(const unsigned char* data,int bytes){
        stream=stb_vorbis_open_memory(data,bytes,nullptr,nullptr);
        if(!stream)return 0;
        auto format=stb_vorbis_get_info(stream);
        return format.channels==2?format.sample_rate:0;
    }
    unsigned length()const {return stb_vorbis_stream_length_in_samples(stream);}
    bool seek(unsigned frame){return stb_vorbis_seek(stream,frame)!=0;}
    int read(int16_t* dst,int frames){
        int total=0;
        while(total<frames){
            int size=stb_vorbis_get_samples_short_interleaved(stream,2,dst+total*2,(frames-total)*2);
            if(size==0){
                if(!stb_vorbis_seek_start(stream))break;
                size=stb_vorbis_get_samples_short_interleaved(stream,2,dst+total*2,(frames-total)*2);
                if(size==0)break;
            }
            total+=size;
        }
        return total;
    }
};
