#include "imu_fusion.h"

#include <math.h>

namespace {

constexpr float DEG_TO_RAD_F = 0.01745329252f;
constexpr float KP = 1.2f;   // proportional gravity correction
constexpr float KI = 0.005f; // slow integral drift trim

} // namespace

void ImuFusion::reset() {
  q_.w = 1.0f;
  q_.x = 0.0f;
  q_.y = 0.0f;
  q_.z = 0.0f;
  intErrX_ = 0.0f;
  intErrY_ = 0.0f;
  intErrZ_ = 0.0f;
}

void ImuFusion::update(const ImuSample& s, float dtSec) {
  if (dtSec <= 0.0f || dtSec > 0.1f) return;

  float gx = s.gx * DEG_TO_RAD_F;
  float gy = s.gy * DEG_TO_RAD_F;
  float gz = s.gz * DEG_TO_RAD_F;

  // skip gravity correction during high linear acceleration so fast swings stay crisp
  float accNormSq = s.ax * s.ax + s.ay * s.ay + s.az * s.az;
  if (accNormSq > 0.36f && accNormSq < 2.56f) {
    float invNorm = 1.0f / sqrtf(accNormSq);
    float ax = s.ax * invNorm;
    float ay = s.ay * invNorm;
    float az = s.az * invNorm;

    // estimated gravity direction from current quaternion
    float vx = 2.0f * (q_.x * q_.z - q_.w * q_.y);
    float vy = 2.0f * (q_.w * q_.x + q_.y * q_.z);
    float vz = q_.w * q_.w - q_.x * q_.x - q_.y * q_.y + q_.z * q_.z;

    // cross product gives tilt error between measured and estimated gravity
    float ex = ay * vz - az * vy;
    float ey = az * vx - ax * vz;
    float ez = ax * vy - ay * vx;

    intErrX_ += ex * KI * dtSec;
    intErrY_ += ey * KI * dtSec;
    intErrZ_ += ez * KI * dtSec;

    gx += KP * ex + intErrX_;
    gy += KP * ey + intErrY_;
    gz += KP * ez + intErrZ_;
  }

  float halfDt = 0.5f * dtSec;
  float dw = (-q_.x * gx - q_.y * gy - q_.z * gz) * halfDt;
  float dx = ( q_.w * gx + q_.y * gz - q_.z * gy) * halfDt;
  float dy = ( q_.w * gy - q_.x * gz + q_.z * gx) * halfDt;
  float dz = ( q_.w * gz + q_.x * gy - q_.y * gx) * halfDt;

  q_.w += dw;
  q_.x += dx;
  q_.y += dy;
  q_.z += dz;

  float qNorm = sqrtf(q_.w * q_.w + q_.x * q_.x + q_.y * q_.y + q_.z * q_.z);
  if (qNorm > 0.0f) {
    float invQ = 1.0f / qNorm;
    q_.w *= invQ;
    q_.x *= invQ;
    q_.y *= invQ;
    q_.z *= invQ;
  } else {
    reset();
  }
}
