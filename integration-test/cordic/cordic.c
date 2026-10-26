#include "cordic.h"
#include "dynamatic/Integration.h"
#include <math.h>
#include <stdlib.h>

float cordic(in_float_t theta, out_float_t a[2], in_float_t cordic_phase[1000],
             in_float_t current_cos, in_float_t current_sin) {

  float factor = 1.0;

  for (int i = 0; i < 1000; i++) {
    float sigma = (theta < 0) ? -1.0 : 1.0;
    float tmp_cos = current_cos;

    current_cos = current_cos - current_sin * sigma * factor;
    current_sin = tmp_cos * sigma * factor + current_sin;

    theta = theta - sigma * cordic_phase[i];
    factor = factor / 2;
  }
  a[0] = current_cos;
  a[1] = current_sin;
  return theta;
}

int main(void) {
  in_float_t theta;
  out_float_t a[2];
  in_float_t cordic_phase[1000];
  in_float_t current_cos = 1;
  in_float_t current_sin = 0;
  // generate cordic_phase
  for (int i = 0; i < 1000; ++i) {
    double div = sqrtf(1 + powf(2, -2 * i));
    cordic_phase[i] = 1 / div;
  }

  theta = 1;
  a[0] = 0;
  a[1] = 0;

  CALL_KERNEL(cordic, theta, a, cordic_phase, current_cos, current_sin);
  return 0;
}
