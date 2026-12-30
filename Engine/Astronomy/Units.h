#pragma once

namespace lsg::units {
inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kKmPerAu = 149597870.7;             // IAU 2012, exact
inline constexpr double kKmPerLightYear = 9460730472580.8;  // Julian year, exact
inline constexpr double kKmPerParsec = kKmPerAu * 648000.0 / kPi;
inline constexpr double kKmPerKiloparsec = kKmPerParsec * 1e3;
inline constexpr double kKmPerMegaparsec = kKmPerParsec * 1e6;
}
