#include"wav_io.h"
#include <cstring> 
#include <cstdlib>

struct WAVData* audioread(const char* filename) {
    FILE* inputFile = fopen(filename, "rb");
    struct WAVData* audio_data = NULL;
    if (inputFile == NULL) {
        perror("文件代开失败!");
        return NULL;
    }

    struct WAVHeader header;
    fread(&header, sizeof(struct WAVHeader), 1, inputFile);

    if (strncmp(header.chunkID, "RIFF", 4) != 0 || strncmp(header.format, "WAVE", 4) != 0) {
        perror("无效文件!");
        fclose(inputFile);
        return NULL;
    }
    printf("音频格式: %hu\n", header.audioFormat);
    printf("声道数: %hu\n", header.numChannels);
    printf("采样率: %hu\n", header.sampleRate);
    printf("采样深度: %hu\n", header.bitsPerSample);

    audio_data = (struct WAVData*)malloc(sizeof(struct WAVData));
    if (audio_data == NULL) {
        perror("内存申请失败!");
        return NULL;
    }
    audio_data->header = header;
    audio_data->sample = (uint8_t*)malloc(header.subchunk2Size);
    if (audio_data->sample == NULL) {
        perror("内存申请失败!");
        free(audio_data);
        return NULL;
    }
    fread(audio_data->sample, header.subchunk2Size, 1, inputFile);
    fclose(inputFile);

    return audio_data;
}

void audiowrite(const char* filename, struct WAVData* audio_data) {
    FILE* outputFile = fopen(filename, "wb");
    if (outputFile == NULL) {
        perror("文件打开失败!");
        return;
    }

    fwrite(&audio_data->header, sizeof(struct WAVHeader), 1, outputFile);
    fwrite(audio_data->sample, audio_data->header.subchunk2Size, 1, outputFile);

    fclose(outputFile);
}