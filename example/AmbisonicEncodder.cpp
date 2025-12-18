#include <iostream>
#include <fstream>
#include "Ambisonics.h"
#include <vector>
#include "wav_io.h"

void multiply_audio_hoa(
    const std::vector<std::vector<float>>& ,
    const std::vector<std::vector<float>>& ,
    std::vector<std::vector<float>>& );

using namespace spaudio;
int main2(int argc, char* argv[])
{
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << "  in.wav  out.wav\n";
        return 1;
    }
    char* inFile = argv[1];
    char* outFile = argv[2];
    
    struct WAVData* audio_data = audioread(inFile);
    if (audio_data == NULL) {
        perror("文件打开失败!");
        return 1;
    }
    
    // Frame Blocks 
    const unsigned int sampleRate = audio_data->header.sampleRate;
    const int nBlockLength = 1024;
    const int nChannelLength = nBlockLength * audio_data->header.numChannels;
    const int blockBytes = nBlockLength * audio_data->header.blockAlign;
    const size_t nBlocks = (audio_data->header.subchunk2Size / blockBytes);
    const size_t Nsamples = audio_data->header.subchunk2Size / audio_data->header.blockAlign;
    
    // Higher ambisonic order means higher spatial resolution and more channels required
    const unsigned int nOrder = 3;
    const unsigned int OrderChannels = (nOrder + 1) * (nOrder + 1);
    // Set the fade time to the length of one block
    const float fadeTimeInMilliSec = 1000.f * (float)nBlockLength / (float)sampleRate;

    // Destination B-format buffer
    // 可只用于object mono中 bed中仅需要hoacoeffs 
    BFormat myBFormat_L, myBFormat_R;
    
    myBFormat_L.Configure(nOrder, true, Nsamples);
    myBFormat_L.Reset();

    myBFormat_R.Configure(nOrder, true, Nsamples);
    myBFormat_R.Reset();

    // Set up and configure the Ambisonics encoder
    AmbisonicEncoder myEncoder,myEncoder_L,myEncoder_R;
    myEncoder.Configure(nOrder, true, sampleRate, 0);
    myEncoder_L.Configure(nOrder, true, sampleRate, fadeTimeInMilliSec);
    myEncoder_R.Configure(nOrder, true, sampleRate, fadeTimeInMilliSec);
    // Set test signal's initial direction in the sound field
    //

    PolarPosition<float> position_L, position_R;
    position_L.azimuth = 30;
    position_L.elevation = 0;
    position_L.distance = 1.f;
    position_R.azimuth = 330;
    position_R.elevation = 0;
    position_R.distance = 1.f;

    myEncoder_L.SetPosition(position_L);
    myEncoder_L.Reset();

    myEncoder_R.SetPosition(position_R);
    myEncoder_R.Reset();



    /*
    std::vector<float> audio_frame_L(Nsamples, 0.0f);
    std::vector<float> audio_frame_R(Nsamples, 0.0f);
    int16_t* audio_src = reinterpret_cast<int16_t*>(audio_data->sample);
    for (size_t i = 0; i < Nsamples; ++i)
    {
        audio_frame_L[i] = audio_src[2 * i + 0] / 32768.0f;
        audio_frame_R[i] = audio_src[2 * i + 1] / 32768.0f;
    }
    */

    
    std::vector<std::vector<float>> audio_frame(audio_data->header.numChannels, std::vector<float>(Nsamples));
    int16_t* audio_src = reinterpret_cast<int16_t*>(audio_data->sample);
    for (size_t i = 0; i < Nsamples; ++i)
    {
        audio_frame[0][i] = audio_src[2 * i + 0] / 32768.0f;
        audio_frame[1][i] = audio_src[2 * i + 1] / 32768.0f;
    }
    
    //  ============================================================= File Process ===============================================  //

    /*
    //把hoacoeffs单独读取出来
    std::vector<float> hoaCoeffs_L(OrderChannels,0.0f), hoaCoeffs_R(OrderChannels, 0.0f);
    myEncoder_L.GetCoefficients(hoaCoeffs_L);
    myEncoder_R.GetCoefficients(hoaCoeffs_R);
    // 两个通道merge起来组合16*2的矩阵
    std::vector<std::vector<float>> hoaCoeffs(audio_data->header.numChannels, std::vector<float>(OrderChannels));
    hoaCoeffs[0] = hoaCoeffs_L;
    hoaCoeffs[1] = hoaCoeffs_R;
    */

    // 直接写成
    
    std::vector<std::vector<float>> hoaCoeffs(audio_data->header.numChannels, std::vector<float>(OrderChannels));
    myEncoder_L.GetCoefficients(hoaCoeffs[0]);
    myEncoder_R.GetCoefficients(hoaCoeffs[1]);

    // 矩阵运算 音频数据为 Nsamples * Channel HOA编码矩阵的大小为 Channel * OrderChannel ----->输出为 Nsamples * OrderChannel
    std::vector<std::vector<float>> hoasig(OrderChannels, std::vector<float>(Nsamples));
    multiply_audio_hoa(audio_frame, hoaCoeffs, hoasig);
   

    // 也可以直接用myEncoder_L.GetCoefficient(nchannel)直接得到对应的一个通道的hoacoeff
    // 此处不再赘述

    
    for (int iBlock = 0; iBlock < nBlocks; ++iBlock)
    {
        // 对于固定声床的编码  实际应该就是hiscoff * mono * dirs ------->hoasig
        // 源代码逻辑只能支持一维数据，计算结果必然不对 需要对Process进行改进 用于支撑立体声或者多声道数据的HOA编码和支撑object的hoaco
        const unsigned int iSamp = iBlock * nBlockLength;
        myEncoder_L.Process(&audio_frame[0][iSamp], nBlockLength, &myBFormat_L, iSamp);
        myEncoder_R.Process(&audio_frame[1][iSamp], nBlockLength, &myBFormat_R, iSamp);

    }
    // 把myBFormat_L 和myBFormat_R的hoasig提取，组成最终的hoasig,跟单帧的对齐结果
    myBFormat_L.operator+=(myBFormat_R);
    std::vector<float> pData(Nsamples, 0.0f);

    myBFormat_L.ExtractStream(pData.data(), 0, Nsamples);
    

    //  ============================================================= Flow Process ===============================================  //

    // 获取HOA数据
    //std::vector<std::vector<float>> hoaCoeffs(audio_data->header.numChannels, std::vector<float>(OrderChannels));
    //myEncoder_L.GetCoefficients(hoaCoeffs[0]);
    //myEncoder_R.GetCoefficients(hoaCoeffs[1]);
    //for (int k = 0;k < OrderChannels;k++)
    //    std::cout << hoaCoeffs[1][k] << std::endl;

    // 以1024帧入帧出的形式 
    std::vector<std::vector<float>> audio_clip(audio_data->header.numChannels, std::vector<float>(nBlockLength));
    std::vector<std::vector<float>> hoasig_clip(nBlockLength, std::vector<float>(OrderChannels));
    //std::vector<std::vector<float>> hoasig(Nsamples, std::vector<float>(OrderChannels));
    for (size_t iBlock = 0; iBlock < nBlocks; ++iBlock)
    {
        uint8_t* offset = reinterpret_cast<uint8_t*>(audio_data->sample);
        offset = offset + iBlock * blockBytes;
        int16_t* audio_src_offset  = reinterpret_cast<int16_t*>(offset);
        for (size_t n = 0; n < audio_data->header.numChannels; n++)
        {
            for (size_t i = 0; i < nBlockLength; ++i)
            {
                audio_clip[n][i] = audio_src_offset[2 * i + n] / 32768.0f;
            }
        }
        //for (size_t i = 0; i < nBlockLength; ++i)
        //{
        //    audio_clip[0][i] = audio_src_offset[2 * i + 0] / 32768.0f;
        //    audio_clip[1][i] = audio_src_offset[2 * i + 1] / 32768.0f;
        //}

        multiply_audio_hoa(audio_clip, hoaCoeffs, hoasig_clip);
        
        printf("当前是第%zu帧\n",iBlock);
        //for (int i = 0; i < nBlockLength; i++)
        //{
        //    std:copy(hoasig_clip[i].begin(), hoasig_clip[i].end(), hoasig[iBlock * nBlockLength + i].begin());
        //}
    }

        

    audiowrite(outFile, audio_data);
    return 0;

    

    /*
    //原版参考代码   
    const unsigned int sampleRate = 48000;
    const int nBlockLength = 512;
    const int nBlocks = 94;
    const int nSigSamples = nBlocks * nBlockLength; // Approximately 1 second @ 48 kHz

    // Higher ambisonic order means higher spatial resolution and more channels required
    const unsigned int nOrder = 3;
    // Set the fade time to the length of one block
    const float fadeTimeInMilliSec = 1000.f * (float)nBlockLength / (float)sampleRate;

    std::vector<float> sinewave(nSigSamples);
    // Fill the vector with a sine wave
    for (int i = 0; i < nSigSamples; ++i)
        sinewave[i] = (float)std::sin((float)M_PI * 2.f * 440.f * (float)i / (float)sampleRate);

    // Destination B-format buffer
    CBFormat myBFormat;
    myBFormat.Configure(nOrder, true, nSigSamples);
    myBFormat.Reset();

    // Set up and configure the Ambisonics encoder
    CAmbisonicEncoder myEncoder;
    myEncoder.Configure(nOrder, true, sampleRate, fadeTimeInMilliSec);

    // Set test signal's initial direction in the sound field
    PolarPoint position;
    position.fAzimuth = 0;
    position.fElevation = 0;
    position.fDistance = 1.f;
    myEncoder.SetPosition(position);
    myEncoder.Reset();
    //本质为 hoasig = hoacoefficient * signal
    for (int iBlock = 0; iBlock < nBlocks; ++iBlock)
    {
        // Update the encoding position to reach by the end of the block
        position.fAzimuth = (float)(iBlock + 1) / (float)nBlocks * 2.f * (float)M_PI;
        myEncoder.SetPosition(position);

        // Encode the first block, writing to the appropriate point of the destination buffer
        const unsigned int iSamp = iBlock * nBlockLength;
        myEncoder.Process(&sinewave[iSamp], nBlockLength, &myBFormat, iSamp);
        //myEncoder.ProcessAccumul(&sinewave[iSamp], nBlockLength, &myBFormat, iSamp);
    }

    */
    
}

/*
 * data        : [Nsamples][numChannels]
 * hoaCoeffs   : [numChannels][OrderChannels]
 * outdata      : [OrderChannels][Nsamples]  (由函数内部 resize)
 */
void multiply_audio_hoa(
    const std::vector<std::vector<float>>& data,
    const std::vector<std::vector<float>>& hoaCoeffs,
    std::vector<std::vector<float>>& outdata)
{
    const std::size_t Nsamples = data[0].size();
    const std::size_t numChannels = data.size();
    const std::size_t OrderChannels = hoaCoeffs[0].size();

    outdata.assign(OrderChannels, std::vector<float>(Nsamples, 0.0f));

    for (std::size_t i = 0; i < Nsamples; ++i)          // 每一帧
    {
        for (std::size_t j = 0; j < OrderChannels; ++j) // 每一阶 HOA 输出
        {
            float sum = 0.0f;
            for (std::size_t k = 0; k < numChannels; ++k)
                sum += data[k][i] * hoaCoeffs[k][j];
            outdata[j][i] = sum;
        }
    }
}
