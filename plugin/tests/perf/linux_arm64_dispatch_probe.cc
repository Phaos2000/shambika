#include "dsp_cpu.h"
#include <sys/auxv.h>
#include <asm/hwcap.h>
#include <cstdio>
#include <cstdlib>
int main(int argc, char** argv) {
  if (argc != 2) return 2;
  const bool hw = (getauxval(AT_HWCAP) & HWCAP_ASIMD) != 0;
  const bool selected = ambika::plugin::DspArm64Smr4NeonEnabled();
  const bool avx = ambika::plugin::DspAvx2Enabled();
  std::printf("HWCAP_ASIMD=%d SMR4_NEON=%d AVX2=%d\n", int(hw), int(selected), int(avx));
  return selected == (std::atoi(argv[1]) != 0) && !avx ? 0 : 1;
}
