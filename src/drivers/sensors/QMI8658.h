#pragma once
#include <stdint.h>

namespace qmi8658 {
bool begin();
bool readMagnitude(float &magnitude);
}
