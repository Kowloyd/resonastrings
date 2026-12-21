#include "Convolution.h"
#include <algorithm>
#include <cmath>

namespace resona::mix
{
FFT::FFT (int order) : n (1 << order), twiddles (static_cast<size_t> (n / 2)), bitReverse (static_cast<size_t> (n))
{
    for (int i = 0; i < n / 2; ++i)
        twiddles[static_cast<size_t> (i)] = std::polar (1.0f, static_cast<float> (-2.0 * 3.141592653589793 * i / n));
    for (int i = 0; i < n; ++i)
    {
        int r = 0;
        for (int b = 0; b < order; ++b)
            r |= ((i >> b) & 1) << (order - 1 - b);
        bitReverse[static_cast<size_t> (i)] = r;
    }
}

void FFT::transform (std::complex<float>* d, bool inv) const noexcept
{
    for (int i = 0; i < n; ++i)
        if (i < bitReverse[static_cast<size_t> (i)])
            std::swap (d[i], d[bitReverse[static_cast<size_t> (i)]]);
    for (int len = 2; len <= n; len <<= 1)
    {
        const int step = n / len;
        for (int i = 0; i < n; i += len)
            for (int k = 0; k < len / 2; ++k)
            {
                auto w = twiddles[static_cast<size_t> (k * step)];
                if (inv)
                    w = std::conj (w);
                const auto u = d[i + k], v = d[i + k + len / 2] * w;
                d[i + k] = u + v;
                d[i + k + len / 2] = u - v;
            }
    }
}

std::unique_ptr<ConvolutionKernel> ConvolutionKernel::build (const std::vector<float>& left, const std::vector<float>& right,
                                                             double sampleRate, double maxSeconds)
{
    auto k = std::make_unique<ConvolutionKernel>();
    k->sampleRate = sampleRate;
    size_t len = std::min (std::min (left.size(), right.size()), static_cast<size_t> (maxSeconds * sampleRate));
    // Trim the silent tail (below -80 dB of the peak).
    float peak = 1.0e-9f;
    for (size_t i = 0; i < len; ++i)
        peak = std::max (peak, std::max (std::abs (left[i]), std::abs (right[i])));
    while (len > 1 && std::max (std::abs (left[len - 1]), std::abs (right[len - 1])) < peak * 1.0e-4f)
        --len;
    double energy = 0.0;
    for (size_t i = 0; i < len; ++i)
        energy += 0.5 * (left[i] * left[i] + right[i] * right[i]);
    const float norm = energy > 0.0 ? static_cast<float> (1.0 / std::sqrt (energy)) * 0.5f : 0.0f;

    k->numPartitions = static_cast<int> ((len + kBlock - 1) / kBlock);
    FFT fft (9);
    const int bins = 2 * kBlock;
    for (int c = 0; c < 2; ++c)
    {
        const auto& src = c == 0 ? left : right;
        k->partitions[c].assign (static_cast<size_t> (k->numPartitions * bins), {});
        for (int p = 0; p < k->numPartitions; ++p)
        {
            auto* d = k->partitions[c].data() + p * bins;
            for (int i = 0; i < kBlock; ++i)
            {
                const size_t s = static_cast<size_t> (p * kBlock + i);
                d[i] = s < len ? src[s] * norm : 0.0f;
            }
            fft.forward (d);
        }
    }
    return k;
}

ConvolutionReverb::~ConvolutionReverb()
{
    auto* p = pending.exchange (nullptr);
    if (p != nullptr && p != reinterpret_cast<ConvolutionKernel*> (1))
        delete p;
    delete retired.exchange (nullptr);
    delete active;
    delete retiredOverflow;
}

void ConvolutionReverb::prepare (double sampleRate)
{
    const int bins = 2 * ConvolutionKernel::kBlock;
    maxPartitions = static_cast<int> (std::ceil (kMaxSeconds * sampleRate / ConvolutionKernel::kBlock));
    for (auto& h : history)
        h.assign (static_cast<size_t> (maxPartitions * bins), {});
    work.assign (static_cast<size_t> (bins), {});
    acc.assign (static_cast<size_t> (bins), {});
    for (int c = 0; c < 2; ++c)
    {
        inBuf[c].assign (ConvolutionKernel::kBlock, 0.0f);
        outBuf[c].assign (ConvolutionKernel::kBlock, 0.0f);
        prevIn[c].assign (ConvolutionKernel::kBlock, 0.0f);
    }
    reset();
}

void ConvolutionReverb::reset() noexcept
{
    for (int c = 0; c < 2; ++c)
    {
        std::fill (history[c].begin(), history[c].end(), std::complex<float> {});
        std::fill (inBuf[c].begin(), inBuf[c].end(), 0.0f);
        std::fill (outBuf[c].begin(), outBuf[c].end(), 0.0f);
        std::fill (prevIn[c].begin(), prevIn[c].end(), 0.0f);
    }
    fill = 0;
    historyPos = 0;
}

bool ConvolutionReverb::setKernel (std::unique_ptr<ConvolutionKernel> kernel)
{
    if (kernel != nullptr && kernel->numPartitions > maxPartitions)
        return false;
    auto* raw = kernel != nullptr ? kernel.release() : reinterpret_cast<ConvolutionKernel*> (1); // 1 = clear
    if (auto* old = pending.exchange (raw); old != nullptr && old != reinterpret_cast<ConvolutionKernel*> (1))
        delete old; // offered but never picked up by the audio thread
    return true;
}

std::unique_ptr<ConvolutionKernel> ConvolutionReverb::takeRetired()
{
    return std::unique_ptr<ConvolutionKernel> (retired.exchange (nullptr));
}

void ConvolutionReverb::processBlock() noexcept
{
    const int B = ConvolutionKernel::kBlock, bins = 2 * B;
    const int P = active->numPartitions;
    for (int c = 0; c < 2; ++c)
    {
        // Overlap-save: [previous block | this block] -> spectrum.
        for (int i = 0; i < B; ++i)
        {
            work[static_cast<size_t> (i)] = prevIn[c][static_cast<size_t> (i)];
            work[static_cast<size_t> (B + i)] = inBuf[c][static_cast<size_t> (i)];
        }
        fft.forward (work.data());
        std::copy (work.begin(), work.end(), history[c].begin() + historyPos * bins);
        std::fill (acc.begin(), acc.end(), std::complex<float> {});
        for (int p = 0; p < P; ++p)
        {
            const int slot = (historyPos - p + P) % P;
            const auto* x = history[c].data() + slot * bins;
            const auto* h = active->partitions[c].data() + p * bins;
            for (int k = 0; k < bins; ++k)
                acc[static_cast<size_t> (k)] += x[k] * h[k];
        }
        fft.inverse (acc.data());
        const float scale = 1.0f / static_cast<float> (bins);
        for (int i = 0; i < B; ++i)
            outBuf[c][static_cast<size_t> (i)] = acc[static_cast<size_t> (B + i)].real() * scale;
        std::copy (inBuf[c].begin(), inBuf[c].end(), prevIn[c].begin());
    }
    historyPos = (historyPos + 1) % P;
}

void ConvolutionReverb::process (const float* inL, const float* inR, float* outL, float* outR, int n, float level) noexcept
{
    if (auto* p = pending.exchange (nullptr))
    {
        auto* old = active;
        active = p == reinterpret_cast<ConvolutionKernel*> (1) ? nullptr : p;
        reset();
        // The old kernel goes back to the message thread for deletion. If the
        // previous one was never collected, keep the newer retiree and let the
        // owner's next takeRetired() run after this (rare double swap).
        if (old != nullptr)
            if (auto* r = retired.exchange (old))
                retiredOverflow = r;
    }
    if (active == nullptr || level <= 0.0f)
        return;
    const int B = ConvolutionKernel::kBlock;
    for (int i = 0; i < n; ++i)
    {
        inBuf[0][static_cast<size_t> (fill)] = inL[i];
        inBuf[1][static_cast<size_t> (fill)] = inR[i];
        outL[i] += level * outBuf[0][static_cast<size_t> (fill)];
        outR[i] += level * outBuf[1][static_cast<size_t> (fill)];
        if (++fill == B)
        {
            fill = 0;
            processBlock();
        }
    }
}
} // namespace resona::mix
