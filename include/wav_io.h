#include <stdio.h>
#include <cstdint>   // C++ ÍÆ¼ö


#ifdef _WIN32
#ifdef SPATIALAUDIO_COMPILATION
#define SPATIALAUDIO_API __declspec(dllexport)
#else
#define SPATIALAUDIO_API __declspec(dllimport)
#endif
#else
#define SPATIALAUDIO_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

    SPATIALAUDIO_API struct WAVData* audioread(const char* filename);
    SPATIALAUDIO_API void audiowrite(const char* filename, struct WAVData* audio_data);

#ifdef __cplusplus
}
#endif

struct WAVHeader {
    char chunkID[4];        
    uint32_t chunkSize;     
    char format[4];         
    char subchunk1ID[4];    
    uint32_t subchunk1Size; 
    uint16_t audioFormat;   
    uint16_t numChannels;   
    uint32_t sampleRate;    
    uint32_t byteRate;      
    uint16_t blockAlign;    
    uint16_t bitsPerSample; 
    char subchunk2ID[4];    
    uint32_t subchunk2Size; 
};
struct WAVData {
    struct WAVHeader header;  
    uint8_t* sample;          
};

//struct WAVData* audioread(const char* filename);

//void audiowrite(const char* filename, struct WAVData* audio_data);
