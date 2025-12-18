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

    // Set up and configure the Ambisonics encoder
    AmbisonicEncoder myEncoder_L, myEncoder_R;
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

    // Set up the decoder for a 5.1 layout
    AmbisonicAllRAD myDecoder;
    myDecoder.Configure(nOrder, nBlockLength, sampleRate, "0+5+0");

    // Configure buffers to hold the decoded signal
    const unsigned int nLdspk = myDecoder.GetSpeakerCount();
    float** ldspkOut = new float* [nLdspk];
    for (int iLdspk = 0; iLdspk < nLdspk; ++iLdspk)
        ldspkOut[iLdspk] = new float[nBlockLength];

    // Decode the Ambisonics signal
    //myDecoder.Process(&myBFormat, nBlockLength, ldspkOut);

    // Cleanup
    for (unsigned iLdspk = 0; iLdspk < nLdspk; ++iLdspk)
        delete[] ldspkOut[iLdspk];
    delete[] ldspkOut;



    /* 原版代码
    * const unsigned int sampleRate = 48000;
    const int nBlockLength = 512;

    // Higher ambisonic order means higher spatial resolution and more channels required
    const unsigned int nOrder = 1;

    std::vector<float> sinewave(nBlockLength);
    // Fill the vector with a sine wave
    for (int i = 0; i < nBlockLength; ++i)
        sinewave[i] = (float)std::sin((float)M_PI * 2.f * 440.f * (float)i / (float)sampleRate);

    // B-format buffer
    CBFormat myBFormat;
    myBFormat.Configure(nOrder, true, nBlockLength);
    myBFormat.Reset();

    // Encode the signal to Ambisonics
    CAmbisonicEncoder myEncoder;
    myEncoder.Configure(nOrder, true, sampleRate, 0);
    PolarPoint position;
    position.fAzimuth = 0;
    position.fElevation = 0;
    position.fDistance = 1.f;
    myEncoder.SetPosition(position);
    myEncoder.Reset();
    myEncoder.Process(sinewave.data(), nBlockLength, &myBFormat);

    // Set up the decoder for a 5.1 layout
    CAmbisonicAllRAD myDecoder;
    myDecoder.Configure(nOrder, nBlockLength, sampleRate, "0+5+0");

    // Configure buffers to hold the decoded signal
    const unsigned int nLdspk = myDecoder.GetSpeakerCount();
    float** ldspkOut = new float* [nLdspk];
    for (int iLdspk = 0; iLdspk < nLdspk; ++iLdspk)
        ldspkOut[iLdspk] = new float[nBlockLength];

    // Decode the Ambisonics signal
    myDecoder.Process(&myBFormat, nBlockLength, ldspkOut);

    // Cleanup
    for (unsigned iLdspk = 0; iLdspk < nLdspk; ++iLdspk)
        delete[] ldspkOut[iLdspk];
    delete[] ldspkOut;
    */
    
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
