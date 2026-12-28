/*
 * cbu - chys's basic utilities
 * Copyright (c) 2019-2025, chys <admin@CHYS.INFO>
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *     * Redistributions of source code must retain the above copyright
 *       notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above copyright
 *       notice, this list of conditions and the following disclaimer in the
 *       documentation and/or other materials provided with the distribution.
 *     * Neither the name of chys <admin@CHYS.INFO> nor the
 *       names of its contributors may be used to endorse or promote products
 *       derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY chys <admin@CHYS.INFO> ''AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL chys <admin@CHYS.INFO> BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "cbu/strings/encoding.h"

#if (defined __i386__ || defined __x86_64__) && __has_include(<x86intrin.h>)
# include <x86intrin.h>
#endif

#include "cbu/common/arch.h"
#include "cbu/common/bit.h"
#include "cbu/strings/faststr.h"

namespace cbu {

char16_t* char32_to_utf16(char16_t* dst, char32_t c) noexcept {
  if (c < 0x10000) {
    if (is_in_utf16_surrogate_range(c)) [[unlikely]] return nullptr;
    *dst++ = char16_t(c);
  } else if (c < 0x110000) {
    dst = char32_non_bmp_to_utf16_surrogates(dst, c);
  } else [[unlikely]] {
    return nullptr;
  }
  return dst;
}

char16_t* char32_to_utf16(char16_t* dst, const char32_t* s, size_t n) noexcept {
  for(; n; --n) {
    dst = char32_to_utf16(dst, *s++);
    if (dst == nullptr) [[unlikely]] break;
  }
  return dst;
}

char16_t* char32_to_utf16_unsafe(char16_t* dst, char32_t c) noexcept {
  if (c < 0x10000) {
    *dst++ = char16_t(c);
  } else {
    dst = char32_non_bmp_to_utf16_surrogates(dst, c);
  }
  return dst;
}

char16_t* char32_to_utf16_unsafe(char16_t* dst, const char32_t* s, size_t n) noexcept {
  for(; n; --n) {
    dst = char32_to_utf16_unsafe(dst, *s++);
  }
  return dst;
}

char8_t* char32_to_utf8(char8_t* w, char32_t u) noexcept {
  if (u < 0x800) {
    if (u < 0x80) {
      *w++ = char8_t(u);
    } else {
#if defined __BMI2__
      w = memdrop_be<uint16_t>(w, _pdep_u32(u, 0x1f3f) | 0xc080u);
#else
      u = (u >> 6) | ((u & 0b111111) << 8) | 0x80c0;
      w = memdrop_le<uint16_t>(w, u);
#endif
    }
  } else if (u < 0x10000) {
    if (is_in_utf16_surrogate_range(u)) [[unlikely]] {
      // UTF-16 surrogate pairs
      return nullptr;
    } else {
#if defined __BMI2__
      uint32_t v = _pdep_u32(u, 0x0f3f3f00) | 0xe0808000;
      *w++ = char8_t(v >> 24);
      w = memdrop_be<uint16_t>(w, uint16_t(v >> 8));
#else
      u = (u >> 12) | ((u & 0b111111'000000) << 2) | ((u & 0b111111) << 16) |
          0x8080e0;
      w = memdrop_le<uint16_t>(w, u);
      *w++ = char8_t(u >> 16);
#endif
    }
  } else {
    if (u < 0x110000) {
#if defined __BMI2__
      w = memdrop_be<uint32_t>(w, _pdep_u32(u, 0x073f3f3f) | 0xf0808080u);
#else
      u = (u >> 18) | ((u & 0b111111'000000'000000) >> 4) |
          ((u & 0b111111'000000) << 10) | ((u & 0b111111) << 24) | 0x808080f0u;
      w = memdrop_le<uint32_t>(w, u);
#endif
    } else {
      return nullptr;
    }
  }
  return w;
}

char8_t* char32_to_utf8_unsafe(char8_t* w, char32_t u) noexcept {
  if (u < 0x800) {
    if (u < 0x80) {
      *w++ = char8_t(u);
    } else {
#if defined __BMI2__
      w = memdrop_be<uint16_t>(w, _pdep_u32(u, 0x1f3f) | 0xc080u);
#else
      u = (u >> 6) | ((u & 0b111111) << 8) | 0x80c0;
      w = memdrop_le<uint16_t>(w, u);
#endif
    }
  } else if (u < 0x10000) {
#if defined __BMI2__
    memdrop_be<uint32_t>(w, _pdep_u32(u, 0x0f3f3f00) | 0xe0808000);
#else
    u = (u >> 12) | ((u & 0b111111'000000) << 2) | ((u & 0b111111) << 16) |
        0x8080e0;
    memdrop_le<uint32_t>(w, u);
#endif
    w += 3;
  } else {
    // Assuming u < 0x110000
#if defined __BMI2__
    w = memdrop_be<uint32_t>(w, _pdep_u32(u, 0x073f3f3f) | 0xf0808080u);
#else
    u = (u >> 18) | ((u & 0b111111'000000'000000) >> 4) |
        ((u & 0b111111'000000) << 10) | ((u & 0b111111) << 24) | 0x808080f0u;
    w = memdrop_le<uint32_t>(w, u);
#endif
  }
  return w;
}

char8_t* char16_to_utf8_unsafe(char8_t* w, char16_t u) noexcept {
  if (u < 0x800) {
    if (u < 0x80) {
      *w++ = char8_t(u);
    } else {
#if defined __BMI2__
      w = memdrop_be<uint16_t>(w, _pdep_u32(u, 0x1f3f) | 0xc080u);
#else
      u = (u >> 6) | ((u & 0b111111) << 8) | 0x80c0;
      w = memdrop_le<uint16_t>(w, u);
#endif
    }
  } else {
#if defined __BMI2__
    memdrop_be<uint32_t>(w, _pdep_u32(u, 0x0f3f3f00) | 0xe0808000);
#else
    uint32_t v = (u >> 12) | ((u & 0b111111'000000) << 2) |
                 ((u & 0b111111) << 16) | 0x8080e0;
    memdrop_le<uint32_t>(w, v);
#endif
    w += 3;
  }
  return w;
}

char8_t* latin1_to_utf8(char8_t* dst, uint8_t c) noexcept {
  if (c < 0x80) {
    *dst++ = c;
  } else {
    dst = cbu::memdrop_le<uint16_t>(dst, (c >> 6) | 0xc0 | ((c & 0xbf) << 8));
  }
  return dst;
}

void encoding_detail::utf16_surrogates_to_utf8(char8_t* w, char16_t a,
                                               char16_t b) noexcept {
  char32_t u = (a << 10) - (0xd800 << 10) + (b - 0xdc00) + 0x10000;
#if defined __BMI2__
  w = memdrop_be<uint32_t>(w, _pdep_u32(u, 0x073f3f3f) | 0xf0808080u);
#else
  *w++ = (u >> 18) + 0xf0u;
  *w++ = ((u >> 12) & 0x3fu) + 0x80u;
  *w++ = ((u >> 6) & 0x3fu) + 0x80u;
  *w++ = (u & 0x3fu) + 0x80u;
#endif
}

char16_t* char32_non_bmp_to_utf16_surrogates(char16_t* w, char32_t c) noexcept {
#ifdef __BMI2__
  uint32_t v = _pdep_u32(uint32_t(c) - 0x10000, 0x3ff03ffu) | 0xd800dc00;
  *(uint32_t*)w = std::rotr(v, 16);
  return w + 2;
#else
  *w++ = 0xd800 + (c >> 10) - (0x10000 >> 10);
  *w++ = 0xdc00 + (c & 0x3ff);
#endif
  return w;
}

char* char32_to_utf8(char* dst, char32_t c) noexcept {
  return reinterpret_cast<char*>(
      char32_to_utf8(reinterpret_cast<char8_t*>(dst), c));
}

char* char32_to_utf8_unsafe(char* dst, char32_t c) noexcept {
  return reinterpret_cast<char*>(
      char32_to_utf8_unsafe(reinterpret_cast<char8_t*>(dst), c));
}

char* char16_to_utf8_unsafe(char* dst, char16_t c) noexcept {
  return reinterpret_cast<char*>(
      char16_to_utf8_unsafe(reinterpret_cast<char8_t*>(dst), c));
}

char* latin1_to_utf8(char* dst, uint8_t c) noexcept {
  return reinterpret_cast<char*>(
      latin1_to_utf8(reinterpret_cast<char8_t*>(dst), c));
}

namespace {

[[maybe_unused]] bool validate_utf8_fallback(const void* ptr,
                                             const void* endptr) noexcept {
  const uint8_t* s = static_cast<const uint8_t*>(ptr);
  const uint8_t* end = static_cast<const uint8_t*>(endptr);
  while (s < end) {
    // Skip ASCII quickly
    if (s + 4 <= end) {
      while (true) {
        uint32_t v_native = mempick<uint32_t>(s) & 0x80808080;
        if (v_native == 0) {
          s += 4;
          if (s + 4 > end) {
            if (s >= end) return true;
            break;
          }
        } else {
          s += ctz(bswap_le(v_native)) / 8;
          break;
        }
      }
    }
    // Slow path
    uint8_t c = *s++;
    if ((c & 0x80) == 0) continue;
    if (c < 0xc2 || c > 0xf4) return false;
    unsigned xl = cbu::utf8_leading_byte_to_trailing_length(c);
    if (s + xl > end) return false;

    if (!validate_utf8_two_bytes(c, *s)) return false;

    if (xl >= 2) {
      uint16_t last_two_bytes = mempick<uint16_t>(s + xl - 2);
      if ((last_two_bytes & 0xc0c0) != 0x8080) return false;
    }
    s += xl;
  }
  return true;
}

#if defined __AVX2__ && defined __BMI__
bool validate_utf8_avx2_bmi(const void* ptr, const void* endptr) noexcept {
  const uint8_t* s = static_cast<const uint8_t*>(ptr);
  const uint8_t* end = static_cast<const uint8_t*>(endptr);

  for (;;) {
#if defined __AVX512VL__ && defined __AVX512BW__
    __m256i v;
    if (s + 32 > end) {
      if (s >= end) return true;
      v = _mm256_maskz_loadu_epi8((1u << (end - s)) - 1, s);
    } else {
      v = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(s));
    }
#else
    if (s + 32 > end) return validate_utf8_fallback(s, end);
    __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(s));
#endif

    // Quickly skip if the chunk is all ASCII
    if (_mm256_testz_si256(v, _mm256_set1_epi8(0x80))) {
      s += 32;
      continue;
    }

    // leading 1: [0xc2, 0xdf]
    __m256i vmask1 = in_range_epi8(v, 0xc2, 0xdf);
    uint32_t mask1 = _mm256_movemask_epi8(vmask1);
    // leading 2: [0xe0, 0xef]
    __m256i vmask2 = __m256i((__v32qi(v) & int8_t(0xf0)) == int8_t(0xe0));
    uint32_t mask2 = _mm256_movemask_epi8(vmask2);
    // leading 3: [0xf0, 0xf4]
    __m256i vmask3 = in_range_epi8(v, 0xf0, 0xf4);
    uint32_t mask3 = _mm256_movemask_epi8(vmask3);
    // following: [0x80, 0xbf]
    __m256i vmaskf = in_range_epi8(v, 0x80, 0xbf);
    uint32_t maskf = _mm256_movemask_epi8(vmaskf);

    uint32_t bad_mask = 0;

    // Is there any byte that's impossible in a legal UTF-8 string?
    bad_mask |= ((mask1 | mask2 | mask3 | maskf) ^ _mm256_movemask_epi8(v));

    // Correct number of following bytes
    bad_mask |=
        (uint32_t(mask1 * 0b10 | mask2 * 0b110 | mask3 * 0b1110) ^ maskf);

    // Check for overlong UTF-8 encoding
    // mask1: Nothing to take special care of

    // mask2:
    // E0       A0..BF (excluding 80..9F)
    // ED       80..9F (excluding A0..BF)
    uint32_t e0 = _mm256_movemask_epi8(__m256i(__v32qi(v) == int8_t(0xe0)));
    uint32_t ed = _mm256_movemask_epi8(__m256i(__v32qi(v) == int8_t(0xed)));
    uint32_t x80_9f = _mm256_movemask_epi8(in_range_epi8(v, 0x80, 0x9f));
    uint32_t a0_bf = maskf ^ x80_9f;
    bad_mask |= ((e0 << 1) & x80_9f) | ((ed << 1) & a0_bf);

    // mask3:
    // F0       90..BF (excluding 80..8F)
    // F4       80..8F (excluding 90..BF)
    uint32_t f0 = _mm256_movemask_epi8(__m256i(__v32qi(v) == int8_t(0xf0)));
    uint32_t f4 = _mm256_movemask_epi8(__m256i(__v32qi(v) == int8_t(0xf4)));
    uint32_t x80_8f = _mm256_movemask_epi8(in_range_epi8(v, 0x80, 0x8f));
    uint32_t x90_bf = maskf ^ x80_8f;
    bad_mask |= ((f0 << 1) & x80_8f) | ((f4 << 1) & (x90_bf));

    if (bad_mask) return false;

    // Now let's see by how many bytes we can advance.
    // Normally we can advance by 32 bytes; but if a character spans the end
    // of the 32-byte chunk, the bytes in the next 32-byte chunk haven't been
    // examined, and we simplify advance by 1/2/3 fewer bytes, so that they
    // will be verified in the next iteration.
    // Here we must use _tzcnt_u32 instead of ctz to ensure that it returns 32
    // (instead of unspecified) if the argument is 0.
    s += _tzcnt_u32((mask1 & 0x80000000) | (mask2 & 0xc0000000) |
                    (mask3 & 0xe0000000));
  }
}
#endif

#if defined __ARM_NEON && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
inline uint64_t neon_utf8_movemask(uint8x16_t mask) noexcept {
  // Each input byte is 0x00 or 0xff.  Shift right by 4 and narrow pairs of
  // bytes so that each input lane becomes one nibble: 0x0 or 0xf.
  return vget_lane_u64(
      vreinterpret_u64_u8(vshrn_n_u16(vreinterpretq_u16_u8(mask), 4)), 0);
}

inline uint8x16_t neon_in_range_u8(uint8x16_t v, uint8_t lo,
                                   uint8_t hi) noexcept {
  return vcleq_u8(vsubq_u8(v, vdupq_n_u8(lo)),
                  vdupq_n_u8(static_cast<uint8_t>(hi - lo)));
}

bool validate_utf8_neon(const void* ptr, const void* endptr) noexcept {
  const uint8_t* s = static_cast<const uint8_t*>(ptr);
  const uint8_t* end = static_cast<const uint8_t*>(endptr);

  for (;;) {
    if (s + 16 > end) return validate_utf8_fallback(s, end);
    uint8x16_t v = vld1q_u8(s);

    // Quickly skip if the chunk is all ASCII.
    uint64_t mask_hi = neon_utf8_movemask(vcltzq_s8(vreinterpretq_s8_u8(v)));
    if (mask_hi == 0) {
      s += 16;
      continue;
    }

    // leading 1: [0xc2, 0xdf]
    uint64_t mask1 =
        neon_utf8_movemask(neon_in_range_u8(v, 0xc2, 0xdf));
    // leading 2: [0xe0, 0xef]
    uint64_t mask2 = neon_utf8_movemask(
        vceqq_u8(vandq_u8(v, vdupq_n_u8(0xf0)), vdupq_n_u8(0xe0)));
    // leading 3: [0xf0, 0xf4]
    uint64_t mask3 =
        neon_utf8_movemask(neon_in_range_u8(v, 0xf0, 0xf4));
    // following: [0x80, 0xbf]
    uint64_t maskf =
        neon_utf8_movemask(neon_in_range_u8(v, 0x80, 0xbf));

    // Each mask has a nibble (0x0 or 0xf) per lane, so advancing one lane
    // corresponds to shifting by four bits.
    uint64_t bad_mask = (mask1 | mask2 | mask3 | maskf) ^ mask_hi;

    // Correct number of following bytes.
    bad_mask |= (((mask1 | mask2 | mask3) << 4) |
                 ((mask2 | mask3) << 8) | (mask3 << 12)) ^ maskf;

    // Check for overlong UTF-8 encoding and UTF-16 surrogates.
    // mask1: Nothing to take special care of

    // mask2:
    // E0       A0..BF (excluding 80..9F)
    // ED       80..9F (excluding A0..BF)
    uint64_t e0 = neon_utf8_movemask(vceqq_u8(v, vdupq_n_u8(0xe0)));
    uint64_t ed = neon_utf8_movemask(vceqq_u8(v, vdupq_n_u8(0xed)));
    uint64_t x80_9f =
        neon_utf8_movemask(neon_in_range_u8(v, 0x80, 0x9f));
    uint64_t a0_bf = maskf ^ x80_9f;
    bad_mask |= ((e0 << 4) & x80_9f) | ((ed << 4) & a0_bf);

    // mask3:
    // F0       90..BF (excluding 80..8F)
    // F4       80..8F (excluding 90..BF)
    uint64_t f0 = neon_utf8_movemask(vceqq_u8(v, vdupq_n_u8(0xf0)));
    uint64_t f4 = neon_utf8_movemask(vceqq_u8(v, vdupq_n_u8(0xf4)));
    uint64_t x80_8f =
        neon_utf8_movemask(neon_in_range_u8(v, 0x80, 0x8f));
    uint64_t x90_bf = maskf ^ x80_8f;
    bad_mask |= ((f0 << 4) & x80_8f) | ((f4 << 4) & x90_bf);

    if (bad_mask) return false;

    // If a character spans the end of the 16-byte chunk, advance fewer bytes
    // so that it is verified again in the next iteration.
    uint64_t crossing =
        (mask1 & 0xf000'0000'0000'0000ull) |
        (mask2 & 0xff00'0000'0000'0000ull) |
        (mask3 & 0xfff0'0000'0000'0000ull);
    s += ctz(crossing) / 4;
  }
}
#endif

}  // namespace

bool validate_utf8(const void* ptr, size_t size) noexcept {
#if defined __AVX2__ && defined __BMI__
  return validate_utf8_avx2_bmi(ptr, static_cast<const char*>(ptr) + size);
#elif defined __ARM_NEON && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
  return validate_utf8_neon(ptr, static_cast<const char*>(ptr) + size);
#else
  return validate_utf8_fallback(ptr, static_cast<const char*>(ptr) + size);
#endif
}

} // namespace cbu
