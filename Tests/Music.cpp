#include "../Desktop/Music.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

int main(){
    std::ifstream file("TorxHelix/SourceArt/SFX_32.ogg",std::ios::binary);
    std::vector<unsigned char> data{std::istreambuf_iterator<char>(file),{}};
    assert(!data.empty());
    MusicDecoder audio;
    assert(audio.open(data.data(),int(data.size()))==44100);
    constexpr unsigned loopLength=44100*852;
    assert(audio.length()==loopLength);
    int16_t start[512]{}, wrapped[1024]{};
    assert(audio.read(start,256)==256);
    assert(audio.seek(loopLength-256));
    assert(audio.read(wrapped,512)==512);
    assert(std::equal(start,start+512,wrapped+512));
    puts("PASS  Supplied 14:12 stereo track decodes and wraps without inserting silence");
}
