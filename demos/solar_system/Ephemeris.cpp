#include "Ephemeris.hpp"

#include <cmath>

namespace minicad::solar {

namespace {

constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
constexpr double kSecondsPerDay = 86400.0;
constexpr double kUnixEpochJulianDate = 2440587.5;

constexpr std::array<Body, kBodyCount> kBodies{{
    {"Sun", 695700.0, 7.25, false, {}, {}, {286.13, 63.87, 84.176, 14.1844000}},
    {"Mercury", 2439.7, 0.034, true,
     {0.38709927, 0.20563593, 7.00497902, 252.25032350, 77.45779628, 48.33076593},
     {0.00000037, 0.00001906, -0.00594749, 149472.67411175, 0.16047689, -0.12534081},
     {281.0103, 61.4155, 329.5988, 6.1385108}},
    {"Venus", 6051.8, 177.36, true,
     {0.72333566, 0.00677672, 3.39467605, 181.97909950, 131.60246718, 76.67984255},
     {0.00000390, -0.00004107, -0.00078890, 58517.81538729, 0.00268329, -0.27769418},
     {272.76, 67.16, 160.20, -1.4813688}},
    {"Earth", 6371.0, 23.44, true,
     {1.00000261, 0.01671123, -0.00001531, 100.46457166, 102.93768193, 0.0},
     {0.00000562, -0.00004392, -0.01294668, 35999.37244981, 0.32327364, 0.0},
     {0.0, 90.0, 190.147, 360.9856235}},
    {"Mars", 3389.5, 25.19, true,
     {1.52371034, 0.09339410, 1.84969142, -4.55343205, -23.94362959, 49.55953891},
     {0.00001847, 0.00007882, -0.00813131, 19140.30268499, 0.44441088, -0.29257343},
     {317.68143, 52.88650, 176.630, 350.89198226}},
    {"Jupiter", 69911.0, 3.13, true,
     {5.20288700, 0.04838624, 1.30439695, 34.39644051, 14.72847983, 100.47390909},
     {-0.00011607, -0.00013253, -0.00183714, 3034.74612775, 0.21252668, 0.20469106},
     {268.056595, 64.495303, 284.95, 870.5360000}},
    {"Saturn", 58232.0, 26.73, true,
     {9.53667594, 0.05386179, 2.48599187, 49.95424423, 92.59887831, 113.66242448},
     {-0.00125060, -0.00050991, 0.00193609, 1222.49362201, -0.41897216, -0.28867794},
     {40.589, 83.537, 38.90, 810.7939024}},
    {"Uranus", 25362.0, 97.77, true,
     {19.18916464, 0.04725744, 0.77263783, 313.23810451, 170.95427630, 74.01692503},
     {-0.00196176, -0.00004397, -0.00242939, 428.48202785, 0.40805281, 0.04240589},
     {257.311, -15.175, 203.81, -501.1600928}},
    {"Neptune", 24622.0, 28.32, true,
     {30.06992276, 0.00859048, 1.77004347, -55.12002969, 44.96476227, 131.78422574},
     {0.00026291, 0.00005105, 0.00035372, 218.45945325, -0.32241464, -0.00508664},
     {299.36, 43.46, 249.978, 536.3128492}},
}};

double centuriesSinceJ2000(double julianDate) { return (julianDate - kJ2000) / kDaysPerCentury; }

double solveKepler(double meanAnomaly, double eccentricity) {
    double eccentricAnomaly = meanAnomaly + eccentricity * std::sin(meanAnomaly);
    for (int i = 0; i < 12; ++i) {
        const double delta = (eccentricAnomaly - eccentricity * std::sin(eccentricAnomaly) - meanAnomaly) /
                             (1.0 - eccentricity * std::cos(eccentricAnomaly));
        eccentricAnomaly -= delta;
        if (std::abs(delta) < 1e-12) {
            break;
        }
    }
    return eccentricAnomaly;
}

Vec3 positionFromEccentricAnomaly(const OrbitalElements& el, double eccentricAnomaly) {
    const double a = el.semiMajorAxisAu;
    const double e = el.eccentricity;
    const double xOrbit = a * (std::cos(eccentricAnomaly) - e);
    const double yOrbit = a * std::sqrt(1.0 - e * e) * std::sin(eccentricAnomaly);

    const double node = el.ascendingNodeDeg * kDegToRad;
    const double perihelionArgument = (el.perihelionLongitudeDeg - el.ascendingNodeDeg) * kDegToRad;
    const double inclination = el.inclinationDeg * kDegToRad;

    const double cw = std::cos(perihelionArgument);
    const double sw = std::sin(perihelionArgument);
    const double cn = std::cos(node);
    const double sn = std::sin(node);
    const double ci = std::cos(inclination);
    const double si = std::sin(inclination);

    const double x = (cw * cn - sw * sn * ci) * xOrbit + (-sw * cn - cw * sn * ci) * yOrbit;
    const double y = (cw * sn + sw * cn * ci) * xOrbit + (-sw * sn + cw * cn * ci) * yOrbit;
    const double z = (sw * si) * xOrbit + (cw * si) * yOrbit;
    return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
}

}  // namespace

std::span<const Body> bodies() { return kBodies; }

OrbitalElements elementsAt(const Body& body, double julianDate) {
    const double t = centuriesSinceJ2000(julianDate);
    const OrbitalElements& base = body.elements;
    const OrbitalElements& rate = body.ratesPerCentury;
    return {base.semiMajorAxisAu + rate.semiMajorAxisAu * t,
            base.eccentricity + rate.eccentricity * t,
            base.inclinationDeg + rate.inclinationDeg * t,
            base.meanLongitudeDeg + rate.meanLongitudeDeg * t,
            base.perihelionLongitudeDeg + rate.perihelionLongitudeDeg * t,
            base.ascendingNodeDeg + rate.ascendingNodeDeg * t};
}

Vec3 heliocentricPositionAu(const Body& body, double julianDate) {
    if (!body.orbitsSun) {
        return {};
    }
    const OrbitalElements el = elementsAt(body, julianDate);
    const double meanAnomalyDeg = std::remainder(el.meanLongitudeDeg - el.perihelionLongitudeDeg, 360.0);
    return positionFromEccentricAnomaly(el, solveKepler(meanAnomalyDeg * kDegToRad, el.eccentricity));
}

std::vector<Vec3> orbitPathAu(const Body& body, double julianDate, int samples) {
    std::vector<Vec3> points;
    if (!body.orbitsSun || samples < 3) {
        return points;
    }
    const OrbitalElements el = elementsAt(body, julianDate);
    points.reserve(static_cast<std::size_t>(samples) + 1);
    for (int i = 0; i <= samples; ++i) {
        const double eccentricAnomaly = 2.0 * 3.14159265358979323846 * i / samples;
        points.push_back(positionFromEccentricAnomaly(el, eccentricAnomaly));
    }
    return points;
}

double orbitalSpeedKmPerSecond(const Body& body, double julianDate) {
    constexpr double kStepDays = 0.01;
    const Vec3 before = heliocentricPositionAu(body, julianDate - kStepDays);
    const Vec3 after = heliocentricPositionAu(body, julianDate + kStepDays);
    const double auPerDay = static_cast<double>(length(after - before)) / (2.0 * kStepDays);
    return auPerDay * kKmPerAu / kSecondsPerDay;
}

double siderealYearDays(const Body& body) {
    if (!body.orbitsSun) {
        return 0.0;
    }
    return 360.0 / body.ratesPerCentury.meanLongitudeDeg * kDaysPerCentury;
}

double rotationPeriodHours(const Body& body) { return 360.0 / std::abs(body.rotation.degreesPerDay) * 24.0; }

Mat4 equatorialToEcliptic() {
    return Mat4::rotation({1.0f, 0.0f, 0.0f}, static_cast<float>(-kObliquityJ2000Deg * kDegToRad));
}

Mat4 bodyOrientation(const Body& body, double julianDate) {
    const RotationModel& r = body.rotation;
    const double days = julianDate - kJ2000;
    const double meridianDeg = std::remainder(r.primeMeridianDeg + r.degreesPerDay * days, 360.0);
    const Vec3 zAxis{0.0f, 0.0f, 1.0f};
    const Vec3 xAxis{1.0f, 0.0f, 0.0f};
    return equatorialToEcliptic() * Mat4::rotation(zAxis, static_cast<float>((r.poleRightAscensionDeg + 90.0) * kDegToRad)) *
           Mat4::rotation(xAxis, static_cast<float>((90.0 - r.poleDeclinationDeg) * kDegToRad)) *
           Mat4::rotation(zAxis, static_cast<float>(meridianDeg * kDegToRad));
}

double julianDateFromUnixSeconds(double seconds) { return seconds / kSecondsPerDay + kUnixEpochJulianDate; }

double julianDateFromCalendar(int year, int month, int day, double hours) {
    if (month <= 2) {
        year -= 1;
        month += 12;
    }
    const int century = year / 100;
    const int gregorian = 2 - century + century / 4;
    return std::floor(365.25 * (year + 4716)) + std::floor(30.6001 * (month + 1)) + day + gregorian - 1524.5 +
           hours / 24.0;
}

CalendarTime calendarFromJulianDate(double julianDate) {
    const double shifted = julianDate + 0.5;
    const double whole = std::floor(shifted);
    const double fraction = shifted - whole;
    const double alpha = std::floor((whole - 1867216.25) / 36524.25);
    const double a = whole + 1.0 + alpha - std::floor(alpha / 4.0);
    const double b = a + 1524.0;
    const double c = std::floor((b - 122.1) / 365.25);
    const double d = std::floor(365.25 * c);
    const double e = std::floor((b - d) / 30.6001);

    CalendarTime time;
    time.day = static_cast<int>(b - d - std::floor(30.6001 * e));
    time.month = static_cast<int>(e < 14.0 ? e - 1.0 : e - 13.0);
    time.year = static_cast<int>(time.month > 2 ? c - 4716.0 : c - 4715.0);
    const int totalMinutes = static_cast<int>(std::floor(fraction * 1440.0 + 1e-6));
    time.hour = totalMinutes / 60;
    time.minute = totalMinutes % 60;
    return time;
}

}  // namespace minicad::solar
