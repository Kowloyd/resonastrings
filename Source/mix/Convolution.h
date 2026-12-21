#pragma once

#include <atomic>
#include <complex>
#include <memory>
#include <vector>

namespace resona::mix
{
/** Radix-2 complex FFT (iterative, in place). */
class FFT
{
public:
    explicit FFT (int order);
    int size() const noexcept { return n; }
    void forward (std::complex<float>* data) const noexcept { transform (data, false); }
    void inverse (std::complex<float>* data) const noexcept { transform (data, true); } ///< unscaled

private:
    void transform (std::complex<float>* data, bool inverse) const noexcept;
    int n;
    std::vector<std::complex<float>> twiddles;
    std::vector<int> bitReverse;
};

/** A prepared impulse response: frequency-domain partitions per channel.
    Built off the audio thread (loading a file), then handed over. */
struct ConvolutionKernel
{
    static constexpr int kBlock = 256;            ///< partition size (adds kBlock samples of pre-delay)
    int numPartitions = 0;
    std::vector<std::complex<float>> partitions[2]; ///< numPartitions x (2*kBlock) bins per channel
    double sampleRate = 48000.0;

    /** Builds from an impulse (left / right, same length); trims silence,
        limits to `maxSeconds` and normalises to unit energy. */
    static std::unique_ptr<ConvolutionKernel> build (const std::vector<float>& left, const std::vector<float>& right,
                                                     double sampleRate, double maxSeconds = 4.0);
};

/** Stereo uniformly partitioned overlap-save convolution (the global
    convolution reverb, fed from the shared send bus). A new kernel is
    swapped in lock-free at a block boundary; the previous one is released
    on the message thread by the owner (see takeRetired()). */
class ConvolutionReverb
{
public:
    ConvolutionReverb() = default;
    ~ConvolutionReverb();
    ConvolutionReverb (const ConvolutionReverb&) = delete;
    ConvolutionReverb& operator= (const ConvolutionReverb&) = delete;
    void prepare (double sampleRate);
    void reset() noexcept;
    static constexpr double kMaxSeconds = 4.0;
    /** Message thread: offer a new kernel (or nullptr to clear). Kernels
        longer than kMaxSeconds at the prepared rate are rejected (false). */
    bool setKernel (std::unique_ptr<ConvolutionKernel> kernel);
    /** Message thread: a kernel the audio thread no longer uses (to delete). */
    std::unique_ptr<ConvolutionKernel> takeRetired();
    bool hasKernel() const noexcept { return active != nullptr; }

    /** Adds level x convolution(in) to out. */
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples, float level) noexcept;

private:
    void processBlock() noexcept;

    FFT fft { 9 }; // 512 points
    std::atomic<ConvolutionKernel*> pending { nullptr };
    std::atomic<ConvolutionKernel*> retired { nullptr };
    ConvolutionKernel* retiredOverflow = nullptr; // freed in the destructor
    ConvolutionKernel* active = nullptr;
    std::vector<std::complex<float>> history[2];   // input spectra, ring of numPartitions
    std::vector<std::complex<float>> work, acc;
    std::vector<float> inBuf[2], outBuf[2], prevIn[2];
    int historyPos = 0, fill = 0, maxPartitions = 0;
};
} // namespace resona::mix
