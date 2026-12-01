/*
 * Copyright (C) 2006-2021  Music Technology Group - Universitat Pompeu Fabra
 *
 * This file is part of Essentia
 *
 * Essentia is free software: you can redistribute it and/or modify it under
 * the terms of the GNU Affero General Public License as published by the Free
 * Software Foundation (FSF), either version 3 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the Affero GNU General Public License
 * version 3 along with this program.  If not, see http://www.gnu.org/licenses/
 */

#include "fftwcomplex.h"

using namespace std;
using namespace essentia;
using namespace standard;

const char* FFTWComplex::name = "FFTC";
const char* FFTWComplex::category = "Standard";
const char* FFTWComplex::description = DOC("This algorithm computes the complex short-term Fourier transform (STFT) of a complex array using the FFT algorithm. If the `negativeFrequencies` flag is off, the resulting fft has a size of (s/2)+1, where s is the size of the input frame. Otherwise, output matches the input size.\n"
"At the moment FFT can only be computed on frames which size is even and non zero, otherwise an exception is thrown.\n"
"\n"
"References:\n"
"  [1] Fast Fourier transform - Wikipedia, the free encyclopedia,\n"
"  http://en.wikipedia.org/wiki/Fft\n\n"
"  [2] Fast Fourier Transform -- from Wolfram MathWorld,\n"
"  http://mathworld.wolfram.com/FastFourierTransform.html");

void FFTWComplex::compute() {
  const auto& signal = _signal.get();
  auto& fft = _fft.get();
  const auto size = signal.size();
  if (size == 0) {
    throw EssentiaException("FFT: Input size cannot be 0");
  }

  ensureFFTObject(size);
  const auto bins = _negativeFrequencies ? size : size / 2 + 1;
  if (&signal == &fft) {
    // The full input is still needed if the output overwrites a prefix of it.
    _fftPlan->execute(signal, std::span{fft}.first(bins));
    fft.resize(bins);
  }
  else {
    fft.resize(bins);
    _fftPlan->execute(signal, fft);
  }
}

void FFTWComplex::configure() {
  ensureFFTObject(parameter("size").toInt());
  _negativeFrequencies = parameter("negativeFrequencies").toBool();
}

void FFTWComplex::ensureFFTObject(std::size_t size) {
  if (size % 2 == 1) {
    throw EssentiaException("FFT: can only compute FFT of arrays which have an even size");
  }
  if (!_fftPlan || _fftPlanSize != size) {
    _fftPlan.emplace(size, ossia::exact_fft::kind::complex_forward);
    _fftPlanSize = size;
  }
}
