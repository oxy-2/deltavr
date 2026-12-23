#pragma once

#include "lsm6dsv.h"

struct Quat {
  float w = 1.0f;
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
};

// lightweight mahony 6-dof complementary filter for low-latency vr orientation
class ImuFusion {
public:
  void reset();
  void update(const ImuSample& s, float dtSec);
  const Quat& orientation() const { return q_; }

private:
  Quat q_;
  float intErrX_ = 0.0f;
  float intErrY_ = 0.0f;
  float intErrZ_ = 0.0f;
};
