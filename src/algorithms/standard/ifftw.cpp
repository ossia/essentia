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

#include "ifftw.h"

using namespace std;
using namespace essentia;
using namespace standard;

const char* IFFTW::name = "IFFT";
const char* IFFTW::category = "Standard";
const char* IFFTW::description = DOC("This algorithm calculates the inverse short-term Fourier transform (STFT) of an array of complex values using the FFT algorithm. The resulting frame has a size of (s-1)*2, where s is the size of the input fft frame. The inverse Fourier transform is not defined for frames which size is less than 2 samples. Otherwise an exception is thrown.\n"
"\n"
"An exception is thrown if the input's size is not larger than 1.\n"
"\n"
"References:\n"
"  [1] Fast Fourier transform - Wikipedia, the free encyclopedia,\n"
"  http://en.wikipedia.org/wiki/Fft\n\n"
"  [2] Fast Fourier Transform -- from Wolfram MathWorld,\n"
"  http://mathworld.wolfram.com/FastFourierTransform.html");

void IFFTW::compute() {
  const auto& fft = _fft.get();
  auto& signal = _signal.get();
  if (fft.size() < 2) {
    throw EssentiaException("IFFT: Input size cannot be 0 or 1");
  }

  const auto size = (fft.size() - 1) * 2;
  ensureFFTObject(size);
  signal.resize(size);
  _fftPlan->execute(fft, signal, _normalize ? Real(1) / Real(size) : Real(1));
}

void IFFTW::configure() {
  ensureFFTObject(parameter("size").toInt());
  _normalize = parameter("normalize").toBool();
}

void IFFTW::ensureFFTObject(std::size_t size) {
  if (!_fftPlan || _fftPlanSize != size) {
    _fftPlan.emplace(size, ossia::exact_fft::kind::real_inverse);
    _fftPlanSize = size;
  }
}
