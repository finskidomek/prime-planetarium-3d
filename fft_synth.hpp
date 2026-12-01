#pragma once
#include <vector>
#include <complex>
#include <cmath>
#include <array>
#include <algorithm>

struct PrimeFFT {
    static constexpr int MAX_N = 1024;
    std::vector<int> sizes = {16, 32, 64, 128, 256, 512, 1024};
    int sizeIdx = 3;
    int N = 128;

    std::array<double, MAX_N> ring{};
    std::array<float, 64> spectrum{};
    int writePos = 0;

    void prevSize() {
        sizeIdx = (sizeIdx - 1 + (int)sizes.size()) % (int)sizes.size();
        N = sizes.at(sizeIdx);
        writePos = 0;
        ring.fill(0.0);
        spectrum.fill(0.0f);
    }

    void nextSize() {
        sizeIdx = (sizeIdx + 1) % (int)sizes.size();
        N = sizes.at(sizeIdx);
        writePos = 0;
        ring.fill(0.0);
        spectrum.fill(0.0f);
    }

    void pushValue(double v) {
        ring.at(writePos) = v;
        writePos = (writePos + 1) % N;
    }

    void compute() {
        std::vector<std::complex<double>> a(N);
        double vStart = ring.at(writePos);
        double vEnd = ring.at((writePos + N - 1) % N);
        double slope = (vEnd - vStart) / std::max(1, N - 1);

        for (int i = 0; i < N; ++i) {
            int idx = (writePos + i) % N;
            double detrended = ring.at(idx) - (vStart + slope * i);
            double win = 0.5 * (1.0 - std::cos(2.0 * 3.14159265358979323846 * i / std::max(1, N - 1)));
            a.at(i) = std::complex<double>(detrended * win, 0.0);
        }

        for (int i = 1, j = 0; i < N; ++i) {
            int bit = N >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap(a.at(i), a.at(j));
        }
        for (int len = 2; len <= N; len <<= 1) {
            double ang = -2.0 * 3.14159265358979323846 / len;
            std::complex<double> wlen(std::cos(ang), std::sin(ang));
            for (int i = 0; i < N; i += len) {
                std::complex<double> w(1.0, 0.0);
                for (int j = 0; j < len / 2; ++j) {
                    auto u = a.at(i + j);
                    auto v = a.at(i + j + len / 2) * w;
                    a.at(i + j) = u + v;
                    a.at(i + j + len / 2) = u - v;
                    w *= wlen;
                }
            }
        }

        int half = N / 2;
        float maxMag = 1e-6f;
        std::vector<float> mags(half, 0.0f);
        for (int k = 1; k < half; ++k) {
            float mag = (float)std::abs(a.at(k));
            if (mag > maxMag) maxMag = mag;
            mags.at(k) = mag;
        }

        spectrum.at(0) = 0.0f;
        for (int b = 1; b < 64; ++b) {
            int idxStart = 1 + ((b - 1) * (half - 1)) / 63;
            int idxEnd = std::max(idxStart + 1, 1 + (b * (half - 1)) / 63);
            float peak = 0.0f;
            for (int k = idxStart; k < std::min(half, idxEnd); ++k) {
                if (mags.at(k) > peak) peak = mags.at(k);
            }
            spectrum.at(b) = std::min(1.0f, peak / maxMag);
        }
    }
};
