#include <gtest/gtest.h>

#include <cmath>

#include "Ephemeris.hpp"

namespace minicad::solar {
namespace {

double eclipticLongitudeDeg(Vec3 p) {
    const double degrees = std::atan2(static_cast<double>(p.y), static_cast<double>(p.x)) * 180.0 / 3.14159265358979323846;
    return degrees < 0.0 ? degrees + 360.0 : degrees;
}

TEST(EphemerisTest, JulianDateRoundTripsThroughTheCalendar) {
    EXPECT_DOUBLE_EQ(julianDateFromUnixSeconds(946728000.0), kJ2000);
    EXPECT_DOUBLE_EQ(julianDateFromCalendar(2000, 1, 1, 12.0), kJ2000);

    const CalendarTime time = calendarFromJulianDate(julianDateFromCalendar(2026, 12, 14, 18.5));
    EXPECT_EQ(time.year, 2026);
    EXPECT_EQ(time.month, 12);
    EXPECT_EQ(time.day, 14);
    EXPECT_EQ(time.hour, 18);
    EXPECT_EQ(time.minute, 30);
}

TEST(EphemerisTest, EarthAtJ2000SitsOppositeTheSunsApparentLongitude) {
    const Vec3 earth = heliocentricPositionAu(bodies()[Earth], kJ2000);
    EXPECT_NEAR(eclipticLongitudeDeg(earth), 280.37 - 180.0, 0.05);
    EXPECT_NEAR(length(earth), 0.9833, 0.0005);
    EXPECT_NEAR(earth.z, 0.0f, 1e-4f);
}

TEST(EphemerisTest, EarthReachesPerihelionInEarlyJanuaryAndAphelionInEarlyJuly) {
    const Body& earth = bodies()[Earth];
    EXPECT_NEAR(length(heliocentricPositionAu(earth, julianDateFromCalendar(2026, 1, 3))), 0.9833, 0.0003);
    EXPECT_NEAR(length(heliocentricPositionAu(earth, julianDateFromCalendar(2026, 7, 6))), 1.0167, 0.0003);
}

TEST(EphemerisTest, OrbitalPeriodsAndSpeedsMatchKnownValues) {
    EXPECT_NEAR(siderealYearDays(bodies()[Earth]), 365.256, 0.01);
    EXPECT_NEAR(siderealYearDays(bodies()[Mercury]), 87.97, 0.05);
    EXPECT_NEAR(siderealYearDays(bodies()[Neptune]) / 365.25, 164.8, 0.5);
    EXPECT_NEAR(orbitalSpeedKmPerSecond(bodies()[Earth], kJ2000), 30.29, 0.05);
}

TEST(EphemerisTest, OrbitPathPassesThroughTheCurrentPosition) {
    const Body& mars = bodies()[Mars];
    const double jd = julianDateFromCalendar(2026, 12, 14);
    const Vec3 position = heliocentricPositionAu(mars, jd);
    float closest = 1e9f;
    for (const Vec3 point : orbitPathAu(mars, jd, 2000)) {
        closest = std::min(closest, distance(point, position));
    }
    EXPECT_LT(closest, 0.002f);
}

TEST(EphemerisTest, EarthsPoleTiltsTowardTheSummerSolstice) {
    const Vec3 pole = bodyOrientation(bodies()[Earth], kJ2000).transformVector({0.0f, 0.0f, 1.0f});
    const float obliquity = static_cast<float>(kObliquityJ2000Deg) * kPi / 180.0f;
    EXPECT_TRUE(approxEqual(pole, Vec3{0.0f, std::sin(obliquity), std::cos(obliquity)}, 1e-5f));
}

TEST(EphemerisTest, PoleOrientationsReproduceAxialTilts) {
    for (std::size_t i = Mercury; i < kBodyCount; ++i) {
        const Body& body = bodies()[i];
        const double jd = kJ2000;
        const Vec3 pole = bodyOrientation(body, jd).transformVector({0.0f, 0.0f, 1.0f});
        const Vec3 now = heliocentricPositionAu(body, jd);
        const Vec3 later = heliocentricPositionAu(body, jd + 1.0);
        const Vec3 orbitNormal = normalize(cross(now, later - now));
        const double tilt = std::acos(static_cast<double>(std::clamp(dot(pole, orbitNormal), -1.0f, 1.0f))) * 180.0 /
                            3.14159265358979323846;
        const bool retrograde = body.rotation.degreesPerDay < 0.0;
        EXPECT_NEAR(retrograde ? 180.0 - tilt : tilt, body.axialTiltDeg, 1.0) << body.name;
    }
}

}  // namespace
}  // namespace minicad::solar
