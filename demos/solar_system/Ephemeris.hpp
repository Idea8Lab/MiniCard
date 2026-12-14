#pragma once

#include <array>
#include <span>
#include <string_view>
#include <vector>

#include "minicad/math/Mat4.hpp"

namespace minicad::solar {

inline constexpr double kJ2000 = 2451545.0;
inline constexpr double kDaysPerCentury = 36525.0;
inline constexpr double kKmPerAu = 149597870.7;
inline constexpr double kObliquityJ2000Deg = 23.4392911;

struct OrbitalElements {
    double semiMajorAxisAu = 0.0;
    double eccentricity = 0.0;
    double inclinationDeg = 0.0;
    double meanLongitudeDeg = 0.0;
    double perihelionLongitudeDeg = 0.0;
    double ascendingNodeDeg = 0.0;
};

struct RotationModel {
    double poleRightAscensionDeg = 0.0;
    double poleDeclinationDeg = 90.0;
    double primeMeridianDeg = 0.0;
    double degreesPerDay = 0.0;
};

struct Body {
    std::string_view name;
    double radiusKm = 0.0;
    double axialTiltDeg = 0.0;
    bool orbitsSun = true;
    OrbitalElements elements;
    OrbitalElements ratesPerCentury;
    RotationModel rotation;
};

enum BodyIndex { Sun, Mercury, Venus, Earth, Mars, Jupiter, Saturn, Uranus, Neptune, kBodyCount };

std::span<const Body> bodies();

OrbitalElements elementsAt(const Body& body, double julianDate);
Vec3 heliocentricPositionAu(const Body& body, double julianDate);
std::vector<Vec3> orbitPathAu(const Body& body, double julianDate, int samples);
double orbitalSpeedKmPerSecond(const Body& body, double julianDate);
double siderealYearDays(const Body& body);
double rotationPeriodHours(const Body& body);

Mat4 equatorialToEcliptic();
Mat4 bodyOrientation(const Body& body, double julianDate);

double julianDateFromUnixSeconds(double seconds);

struct CalendarTime {
    int year = 2000;
    int month = 1;
    int day = 1;
    int hour = 0;
    int minute = 0;
};

CalendarTime calendarFromJulianDate(double julianDate);
double julianDateFromCalendar(int year, int month, int day, double hours = 0.0);

}  // namespace minicad::solar
