/*
egmake, Enhanced GNU make
Copyright (C) 2014-2023, chys <admin@CHYS.INFO>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <string.h>

#ifdef __aarch64__
#include <asm/hwcap.h>
#include <sys/auxv.h>

#ifndef AT_HWCAP3
#define AT_HWCAP3 29
#endif
#endif

#include "util.h"

#ifdef __aarch64__
struct hwcap_feature {
  unsigned long mask;
  const char* option;
  size_t len;
};

#define HWCAP_FEATURE(mask, option) { (mask), (option), sizeof(option) - 1 }

// Clang 21+ does not expose a separate -march option for every HWCAP bit.
// Where multiple bits share an option (e.g. FPHP+ASIMDHP -> +fp16), require
// all bits to be present before enabling it.
static const struct hwcap_feature kHwcapFeatures[] = {
    HWCAP_FEATURE(HWCAP_FP, "+fp"),
    HWCAP_FEATURE(HWCAP_AES, "+aes"),
    HWCAP_FEATURE(HWCAP_SHA2, "+sha2"),
    HWCAP_FEATURE(HWCAP_CRC32, "+crc"),
    HWCAP_FEATURE(HWCAP_ATOMICS, "+lse"),
    HWCAP_FEATURE(HWCAP_FPHP | HWCAP_ASIMDHP, "+fp16"),
    HWCAP_FEATURE(HWCAP_ASIMDRDM, "+rdm"),
    HWCAP_FEATURE(HWCAP_JSCVT, "+jscvt"),
    HWCAP_FEATURE(HWCAP_FCMA, "+fcma"),
    HWCAP_FEATURE(HWCAP_LRCPC, "+rcpc"),
    HWCAP_FEATURE(HWCAP_SHA3, "+sha3"),
    HWCAP_FEATURE(HWCAP_SM4, "+sm4"),
    HWCAP_FEATURE(HWCAP_ASIMDDP, "+dotprod"),
    HWCAP_FEATURE(HWCAP_SVE, "+sve"),
    HWCAP_FEATURE(HWCAP_ASIMDFHM, "+fp16fml"),
    HWCAP_FEATURE(HWCAP_DIT, "+dit"),
    HWCAP_FEATURE(HWCAP_FLAGM, "+flagm"),
    HWCAP_FEATURE(HWCAP_SSBS, "+ssbs"),
    HWCAP_FEATURE(HWCAP_SB, "+sb"),
    HWCAP_FEATURE(HWCAP_PACA | HWCAP_PACG, "+pauth"),
    HWCAP_FEATURE(HWCAP_GCS, "+gcs"),
    HWCAP_FEATURE(HWCAP_CMPBR, "+cmpbr"),
    HWCAP_FEATURE(HWCAP_FPRCVT, "+fprcvt"),
    HWCAP_FEATURE(HWCAP_F8MM8, "+f8f16mm"),
    HWCAP_FEATURE(HWCAP_F8MM4, "+f8f32mm"),
    HWCAP_FEATURE(HWCAP_SVE_F16MM, "+sve-f16f32mm"),
    HWCAP_FEATURE(HWCAP_SVE_AES2, "+sve-aes2"),
    HWCAP_FEATURE(HWCAP_SVE_BFSCALE, "+sve-bfscale"),
    HWCAP_FEATURE(HWCAP_SVE2P2, "+sve2p2"),
    HWCAP_FEATURE(HWCAP_SME2P2, "+sme2p2"),
    HWCAP_FEATURE(HWCAP_SME_SBITPERM, "+ssve-bitperm"),
    HWCAP_FEATURE(HWCAP_SME_AES, "+ssve-aes"),
    HWCAP_FEATURE(HWCAP_SME_SFEXPA, "+ssve-fexpa"),
    HWCAP_FEATURE(HWCAP_SME_STMOP, "+sme-tmop"),
    HWCAP_FEATURE(HWCAP_SME_SMOP4, "+sme-mop4"),
};

static const struct hwcap_feature kHwcap2Features[] = {
    HWCAP_FEATURE(HWCAP2_SVE2, "+sve2"),
    HWCAP_FEATURE(HWCAP2_SVEAES | HWCAP2_SVEPMULL, "+sve-aes"),
    HWCAP_FEATURE(HWCAP2_SVEBITPERM, "+sve-bitperm"),
    HWCAP_FEATURE(HWCAP2_SVESHA3, "+sve-sha3"),
    HWCAP_FEATURE(HWCAP2_SVESM4, "+sve-sm4"),
    HWCAP_FEATURE(HWCAP2_SVEF32MM, "+f32mm"),
    HWCAP_FEATURE(HWCAP2_SVEF64MM, "+f64mm"),
    HWCAP_FEATURE(HWCAP2_I8MM, "+i8mm"),
    HWCAP_FEATURE(HWCAP2_BF16, "+bf16"),
    HWCAP_FEATURE(HWCAP2_RNG, "+rng"),
    HWCAP_FEATURE(HWCAP2_BTI, "+bti"),
    HWCAP_FEATURE(HWCAP2_MTE, "+memtag"),
    HWCAP_FEATURE(HWCAP2_SME, "+sme"),
    HWCAP_FEATURE(HWCAP2_SME_I16I64, "+sme-i16i64"),
    HWCAP_FEATURE(HWCAP2_SME_F64F64, "+sme-f64f64"),
    HWCAP_FEATURE(HWCAP2_SME_FA64, "+sme-fa64"),
    HWCAP_FEATURE(HWCAP2_WFXT, "+wfxt"),
    HWCAP_FEATURE(HWCAP2_CSSC, "+cssc"),
    HWCAP_FEATURE(HWCAP2_SVE2P1, "+sve2p1"),
    HWCAP_FEATURE(HWCAP2_SME2, "+sme2"),
    HWCAP_FEATURE(HWCAP2_SME2P1, "+sme2p1"),
    HWCAP_FEATURE(HWCAP2_SME_B16B16, "+sme-b16b16"),
    HWCAP_FEATURE(HWCAP2_SME_F16F16, "+sme-f16f16"),
    HWCAP_FEATURE(HWCAP2_MOPS, "+mops"),
    HWCAP_FEATURE(HWCAP2_HBC, "+hbc"),
    HWCAP_FEATURE(HWCAP2_SVE_B16B16, "+sve-b16b16"),
    HWCAP_FEATURE(HWCAP2_LRCPC3, "+rcpc3"),
    HWCAP_FEATURE(HWCAP2_LSE128, "+lse128"),
    HWCAP_FEATURE(HWCAP2_LUT, "+lut"),
    HWCAP_FEATURE(HWCAP2_FAMINMAX, "+faminmax"),
    HWCAP_FEATURE(HWCAP2_F8CVT, "+fp8"),
    HWCAP_FEATURE(HWCAP2_F8FMA, "+fp8fma"),
    HWCAP_FEATURE(HWCAP2_F8DP4, "+fp8dot4"),
    HWCAP_FEATURE(HWCAP2_F8DP2, "+fp8dot2"),
    HWCAP_FEATURE(HWCAP2_SME_LUTV2, "+sme-lutv2"),
    HWCAP_FEATURE(HWCAP2_SME_F8F16, "+sme-f8f16"),
    HWCAP_FEATURE(HWCAP2_SME_F8F32, "+sme-f8f32"),
    HWCAP_FEATURE(HWCAP2_SME_SF8FMA, "+ssve-fp8fma"),
    HWCAP_FEATURE(HWCAP2_SME_SF8DP4, "+ssve-fp8dot4"),
    HWCAP_FEATURE(HWCAP2_SME_SF8DP2, "+ssve-fp8dot2"),
};

static const struct hwcap_feature kHwcap3Features[] = {
    HWCAP_FEATURE(HWCAP3_LSFE, "+lsfe"),
    HWCAP_FEATURE(HWCAP3_LS64, "+ls64"),
};

#undef HWCAP_FEATURE

static char* append_features(char* w, unsigned long hwcap,
                             const struct hwcap_feature* features,
                             size_t num_features) {
  for (size_t i = 0; i < num_features; ++i) {
    if ((hwcap & features[i].mask) == features[i].mask) {
      w = Mempcpy(w, features[i].option, features[i].len);
    }
  }
  return w;
}

static char* gen_aarch64(char* w) {
  // Do not add -msve-vector-bits.  It appears clang actually generates worse
  // code with fixed vector width: with scalable bits, it only uses SVE in loop
  // vectorization, which is good; with fixed width, it even attempts to use
  // SVE when storing 16 or 32 bits of zeros, resulting in longer code.
  w = append_features(
      w, getauxval(AT_HWCAP), kHwcapFeatures,
      sizeof(kHwcapFeatures) / sizeof(kHwcapFeatures[0]));
  w = append_features(
      w, getauxval(AT_HWCAP2), kHwcap2Features,
      sizeof(kHwcap2Features) / sizeof(kHwcap2Features[0]));
  w = append_features(
      w, getauxval(AT_HWCAP3), kHwcap3Features,
      sizeof(kHwcap3Features) / sizeof(kHwcap3Features[0]));
  return w;
}
#endif

// Generate "-march=native+***" for clang.
// Clang 21+ still fails to detect some usable features with "-march=native".
char *func_clang_march_native(const char *nm, unsigned int argc, char **argv) {
#ifdef __aarch64__
  char buffer[1024];
  char* w = Mempcpy(buffer, "-march=native", strlen("-march=native"));
  w = gen_aarch64(w);
  return strdup_to_gmk_with_len(buffer, w - buffer);
#else
  return strdup_to_gmk("-march=native");
#endif
}

/*
MAKEFILE-TEST-BEGIN

test:
	echo "$(EGM.clang_march_native )" | grep -F -- '-march=native'

MAKEFILE-TEST-END
*/
