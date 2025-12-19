#include "Ambisonics.h"
#include "wav_io.h"


static void multiply_audio_hoa(
    const std::vector<std::vector<float>>&,
    const std::vector<std::vector<float>>&,
    std::vector<std::vector<float>>&);
using namespace spaudio;

int main(int argc, char* argv[])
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

    
    // 可只用于object mono中 bed中仅需要hoacoeffs 
    BFormat myBFormat, myBFormat_L, myBFormat_R;

    myBFormat.Configure(nOrder, true, Nsamples);
    myBFormat.Reset();

    myBFormat_L.Configure(nOrder, true, Nsamples);
    myBFormat_L.Reset();

    myBFormat_R.Configure(nOrder, true, Nsamples);
    myBFormat_R.Reset();
    
    
    
    
    // Set up and configure the Ambisonics encoder
    AmbisonicEncoder myEncoder_L, myEncoder_R;
    myEncoder_L.Configure(nOrder, true, sampleRate, fadeTimeInMilliSec);
    myEncoder_R.Configure(nOrder, true, sampleRate, fadeTimeInMilliSec);
    // Set test signal's initial direction in the sound field
    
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

    std::vector<std::vector<float>> audio_frame(audio_data->header.numChannels, std::vector<float>(Nsamples));
    int16_t* audio_src = reinterpret_cast<int16_t*>(audio_data->sample);
    for (size_t i = 0; i < Nsamples; ++i)
    {
        audio_frame[0][i] = audio_src[2 * i + 0] / 32768.0f;
        audio_frame[1][i] = audio_src[2 * i + 1] / 32768.0f;
    }

    std::vector<std::vector<float>> hoaCoeffs(audio_data->header.numChannels, std::vector<float>(OrderChannels));
    myEncoder_L.GetCoefficients(hoaCoeffs[0]);
    myEncoder_R.GetCoefficients(hoaCoeffs[1]);

    std::vector<std::vector<float>> hoasig(Nsamples, std::vector<float>(OrderChannels));
    multiply_audio_hoa(audio_frame, hoaCoeffs, hoasig);

    for (int iBlock = 0; iBlock < nBlocks; ++iBlock)
    {
        // 对于固定声床的编码  实际应该就是hiscoff * mono * dirs ------->hoasig
        // 推荐方式  可以兼容 bed object hoa等格式
        const unsigned int iSamp = iBlock * nBlockLength;
        myEncoder_L.Process(&audio_frame[0][iSamp], nBlockLength, &myBFormat_L, iSamp);
        myEncoder_R.Process(&audio_frame[1][iSamp], nBlockLength, &myBFormat_R, iSamp);

    }
    myBFormat.operator+=(myBFormat_L);
    myBFormat.operator+=(myBFormat_R);


    // Set up the decoder for a 5.1 layout
    AmbisonicAllRAD myDecoder;
    myDecoder.Configure(nOrder, Nsamples, sampleRate, "0+5+0");

    // Configure buffers to hold the decoded signal
    const unsigned int nLdspk = myDecoder.GetSpeakerCount();
    float** ldspkOut = new float* [nLdspk];
    for (int iLdspk = 0; iLdspk < nLdspk; ++iLdspk)
        ldspkOut[iLdspk] = new float[Nsamples];

    // Decode the Ambisonics signal
    myDecoder.Process(&myBFormat, Nsamples, ldspkOut);

    // Write the layout signal
    audio_data->header.subchunk2Size = audio_data->header.subchunk2Size * nLdspk / audio_data->header.numChannels;
    audio_data->header.numChannels = nLdspk;
    audio_data->header.blockAlign = audio_data->header.bitsPerSample * audio_data->header.numChannels / 8;
    audio_data->header.byteRate = audio_data->header.blockAlign * audio_data->header.sampleRate;
    
    //转换成16bit
    auto* out_pcm = new int16_t[audio_data->header.numChannels * Nsamples];   // 最终一维缓冲();
    for (size_t smp = 0; smp < Nsamples; ++smp)
        for (size_t ch = 0; ch < audio_data->header.numChannels; ++ch)
            out_pcm[smp * audio_data->header.numChannels + ch] = ldspkOut[ch][smp] * 32767.f;   // 交错

    //转换为uint8_t
    audio_data->sample = reinterpret_cast<uint8_t*>(out_pcm);
    
    audiowrite(outFile, audio_data);

    // Cleanup
    for (unsigned iLdspk = 0; iLdspk < nLdspk; ++iLdspk)
        delete[] ldspkOut[iLdspk];
    delete[] ldspkOut;

    
}

/*
 * data        : [Nsamples][numChannels]
 * hoaCoeffs   : [numChannels][OrderChannels]
 * outdata      : [Nsamples][OrderChannels]  (由函数内部 resize)
 */
static void multiply_audio_hoa(
    const std::vector<std::vector<float>>& data,
    const std::vector<std::vector<float>>& hoaCoeffs,
    std::vector<std::vector<float>>& outdata)
{
    const std::size_t Nsamples = data[0].size();
    const std::size_t numChannels = data.size();
    const std::size_t OrderChannels = hoaCoeffs[0].size();

    outdata.assign(Nsamples, std::vector<float>(OrderChannels, 0.0f));

    for (std::size_t i = 0; i < Nsamples; ++i)          // 每一帧
    {
        for (std::size_t j = 0; j < OrderChannels; ++j) // 每一阶 HOA 输出
        {
            float sum = 0.0f;
            for (std::size_t k = 0; k < numChannels; ++k)
                sum += data[k][i] * hoaCoeffs[k][j];
            outdata[i][j] = sum;
        }
    }
}
