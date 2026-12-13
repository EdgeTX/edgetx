#pragma once
#include <stdint.h>

struct G11pStockDiag {
  int id = -1; // bit 0 PB7, bit 1 PE6, bit 2 PI9; -1 = mux/sample invalid
  unsigned n = 0, pc1 = 0, pc0 = 0; // mean ADC codes from paired conversions
};

inline int g11pStrapId(unsigned first, unsigned changed, bool unclaimed)
{
  return unclaimed && !changed && first < 8 ? int(first) : -1;
}
inline unsigned g11pStockScale(unsigned code, unsigned divisor)
{
  return unsigned((uint64_t(code) * 3300000u) / (divisor * 4096u));
}
inline int g11pStockClass(int id, unsigned a, unsigned c)
{
  if (id < 0 || id > 7) return -1;
  if (!id) return a > 5000 ? 0 : 2;
  return a <= 5000 && c <= 5000 ? 2 : (a > c ? 0 : 1);
}
inline int g11pEstimate(const G11pStockDiag& d)
{
  if (!d.n || d.id < 0 || d.id > 7 || d.pc1 >= 4095 || d.pc0 >= 4095) return -1;
  return g11pStockClass(d.id, g11pStockScale(d.pc1, 358),
                        g11pStockScale(d.pc0, d.id ? 358 : 500));
}
G11pStockDiag g11pReadStockDiag();
