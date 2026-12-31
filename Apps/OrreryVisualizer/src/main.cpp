// Orrery VR -- visualizer.
// Copyright (c) 2026 Rene Jensen. MIT licence; see /LICENSE.

// First light: a window you can look around in, showing the sky OrreryLibrary
// computes, with the numbers on screen beside it.
//
// This is an instrument, not the product. Pillar §1 of CLAUDE.md says the user
// stands on Earth and looks up; this is the cheapest possible way to find out
// whether what they would see is right. Everything here is in service of being
// *checkable*: the panel prints what the ephemeris said, the discs subtend the
// angle it reported, and the same inputs through orrery-server must produce the
// same numbers.
//
// See Documentation/Planning/0005-Visualizer.md.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include <raylib.h>
#include <raygui.h>

#include <orrery/Epoch.hpp>
#include <orrery/Kernels.hpp>
#include <orrery/Observer.hpp>
#include <orrery/Sky.hpp>

#include <visualizer/Projection.hpp>
#include <visualizer/Ribbon.hpp>

namespace {

using orreryvis::Horizon;
using orreryvis::RibbonSlot;
using orreryvis::RibbonUnit;
using orreryvis::Vec3;

constexpr int kDefaultWidth = 1400;
constexpr int kDefaultHeight = 860;
constexpr int kPanelWidth = 340;

// The sky is drawn on a sphere of this radius. The value is arbitrary -- only
// directions matter -- but it must sit comfortably inside the camera's near and
// far planes, and be large enough that a half-degree disc is not rounded away.
constexpr double kSkyRadius = 100.0;

// Astrolabe Gothic, in its cheapest possible form: tarnished brass on a night
// sky. Pillar §1 of the aesthetic, costing nothing.
constexpr Color kBackground{8, 10, 16, 255};
constexpr Color kGrid{72, 62, 40, 255};
constexpr Color kGridBelow{42, 37, 27, 255};
constexpr Color kHorizonLine{168, 138, 80, 255};
constexpr Color kCardinal{214, 180, 110, 255};
constexpr Color kMeridian{96, 82, 52, 255};
constexpr Color kStar{226, 230, 240, 255};
constexpr Color kSunColour{255, 214, 120, 255};
constexpr Color kMoonColour{222, 222, 212, 255};
constexpr Color kReadout{198, 166, 100, 255};
constexpr Color kWarning{232, 120, 90, 255};

// Each ribbon gets its own hue so the two can be told apart where they overlap,
// and each side of now gets its own shade of that hue. The sign is in the label
// too; colour alone would be a thing to memorise rather than to read.
constexpr Color kMoonGhostFuture{120, 150, 190, 255};  // cool blue, ahead
constexpr Color kMoonGhostPast{150, 125, 185, 255};    // violet, behind
constexpr Color kSunGhostFuture{245, 200, 110, 255};   // bright brass, ahead
constexpr Color kSunGhostPast{214, 142, 92, 255};      // tarnished copper, behind

// About how many ghosts on one ribbon may carry a label. The Moon's twenty nights
// all fit; a year of weekly Sun samples is 104 and gets thinned, because a
// hundred dates on screen is noise and noise on an instrument is a defect.
constexpr int kMaximumGhostLabels = 20;

/// Everything the user can change that alters what the sky looks like.
struct Controls {
    float latitude = 55.6761f;   // Copenhagen, where the question was first asked
    float longitude = 12.5683f;  // east-positive
    char utc[40] = "2026-06-12T20:00:00";
    float starMagnitudeLimit = 5.0f;
    // The two ribbons, each in the unit that makes it legible: the Moon marches
    // about 13 degrees a day, the Sun barely moves in a day and needs weeks.
    int moonRibbonDays = 10;    // +/- civil days
    int sunRibbonWeeks = 10;    // +/- civil weeks
    bool showMoonRibbon = true;
    bool showSunRibbon = true;
    bool showGrid = true;
    bool showBelowHorizon = true;
    bool exaggerateDiscs = true;
    float discScale = 8.0f;
    bool apparent = true;  // LT+S, versus raw geometry
};

/// True when the place, instant or aberration moved, so everything the library
/// told us is stale. Deliberately exact float comparison: we want "did this value
/// move at all", not "is it close".
bool vantageDiffers(const Controls& left, const Controls& right) {
    return left.latitude != right.latitude || left.longitude != right.longitude ||
           std::strcmp(left.utc, right.utc) != 0 || left.apparent != right.apparent;
}

/// True when the instant's own snapshot needs recomputing.
bool skyInputsDiffer(const Controls& left, const Controls& right) {
    return vantageDiffers(left, right) ||
           left.starMagnitudeLimit != right.starMagnitudeLimit;
}

/// True when the ribbons need recomputing.
///
/// Separate from the snapshot on purpose. A year of weekly Sun samples is a
/// hundred-odd ephemeris lookups, and dragging the magnitude slider has no
/// business paying for them.
bool ribbonInputsDiffer(const Controls& left, const Controls& right) {
    return vantageDiffers(left, right) || left.moonRibbonDays != right.moonRibbonDays ||
           left.sunRibbonWeeks != right.sunRibbonWeeks ||
           left.showMoonRibbon != right.showMoonRibbon ||
           left.showSunRibbon != right.showSunRibbon;
}

/// One thing in the sky, flattened for drawing.
///
/// Built once per recompute rather than per frame: it turns the library's two
/// different shapes (Apparition and StarSighting) into the single shape the
/// renderer and the crosshair read-out both want.
struct Drawable {
    std::string label;
    Horizon horizon{};
    orrery::EquatorialCoordinates equatorial{};
    double angularDiameterDegrees = 0.0;  // zero for stars: they are points
    double magnitude = 0.0;
    double rangeKm = 0.0;
    double illuminatedFraction = 0.0;
    bool isStar = true;
};

/// One echo of one body on the Time Ribbon.
///
/// It carries its body's identity and its own colour because there is more than
/// one ribbon now: a Sun ghost and a Moon ghost are the same shape of data and
/// must not be the same thing on screen.
struct Ghost {
    std::string label;        ///< what is drawn beside it; empty when thinned out
    std::string offsetLabel;  ///< always filled: "+3 d", "-7 w"
    std::string date;         ///< always filled: the civil date of this sample
    std::string body;         ///< the NAIF name, so a third ribbon needs no new field
    Horizon horizon{};
    Color colour{};
    double opacity = 1.0;
    double angularDiameterDegrees = 0.0;
    double illuminatedFraction = 0.0;
};

/// The sky at the instant on the clock.
struct Scene {
    std::vector<Drawable> objects;
    std::string epochUtc;
    std::string error;
};

/// Both ribbons, flattened into one list. The Sun's samples come first so that
/// Moon ghosts draw over them where the two cross.
struct Ribbons {
    std::vector<Ghost> ghosts;
    std::string error;
};

Horizon toHorizon(const orrery::HorizonCoordinates& coordinates) {
    return Horizon{coordinates.azimuthDegrees, coordinates.elevationDegrees};
}

orrery::Observer observerFrom(const Controls& controls) {
    return orrery::Observer::on(
        orrery::body::earth(),
        orrery::SurfaceLocation{.latitudeDegrees = static_cast<double>(controls.latitude),
                                .longitudeDegrees = static_cast<double>(controls.longitude),
                                .altitudeMetres = 0.0});
}

orrery::Aberration aberrationFrom(const Controls& controls) {
    return controls.apparent ? orrery::Aberration::Apparent : orrery::Aberration::Geometric;
}

Scene computeScene(const Controls& controls) {
    Scene scene;

    const auto epoch = orrery::Epoch::fromUtc(controls.utc);
    if (!epoch) {
        scene.error = epoch.error().describe();
        return scene;
    }
    scene.epochUtc = epoch->toUtc(0).value_or(controls.utc);

    const orrery::Observer observer = observerFrom(controls);
    const orrery::Aberration aberration = aberrationFrom(controls);

    const orrery::SkyRequest request{
        .bodies = {orrery::body::sun(), orrery::body::moon()},
        .includeStars = true,
        .starMagnitudeLimit = static_cast<double>(controls.starMagnitudeLimit),
        .aberration = aberration,
    };

    const auto observed = observeSky(observer, *epoch, request);
    if (!observed) {
        scene.error = observed.error().describe();
        return scene;
    }

    for (const orrery::Apparition& apparition : observed->bodies) {
        if (!apparition.horizon) {
            continue;  // no horizon means no sky position to draw
        }
        scene.objects.push_back(Drawable{
            .label = apparition.body.naifName(),
            .horizon = toHorizon(*apparition.horizon),
            .equatorial = apparition.equatorial,
            .angularDiameterDegrees = apparition.angularDiameterDegrees,
            .magnitude = 0.0,
            .rangeKm = apparition.rangeKm,
            .illuminatedFraction = apparition.illuminatedFraction,
            .isStar = false,
        });
    }

    for (const orrery::StarSighting& sighting : observed->stars) {
        if (!sighting.horizon) {
            continue;
        }
        scene.objects.push_back(Drawable{
            .label = std::string{sighting.name},
            .horizon = toHorizon(*sighting.horizon),
            .equatorial = sighting.equatorial,
            .angularDiameterDegrees = 0.0,
            .magnitude = sighting.visualMagnitude,
            .rangeKm = 0.0,
            .illuminatedFraction = 0.0,
            .isStar = true,
        });
    }

    return scene;
}

/// One ribbon: one body, sampled at the same clock time either side of now.
///
/// Civil days throughout, never 86 400 seconds -- see pillar §5 and 0003. Two
/// calls to dailySeries because it only walks one way from its start, and
/// ribbonSlots() reconciles them.
void appendRibbon(Ribbons& ribbons, const orrery::Observer& observer, const Controls& controls,
                  const orrery::Body& body, RibbonUnit unit, int halfSpan, Color pastColour,
                  Color futureColour) {
    if (halfSpan < 1) {
        return;
    }

    const int samples = orreryvis::halfSeriesCount(halfSpan);
    const int stride = orreryvis::daysPerSample(unit);

    const auto past = orrery::dailySeries(controls.utc, -samples, stride);
    const auto future = orrery::dailySeries(controls.utc, samples, stride);
    if (!past || !future) {
        ribbons.error = past ? future.error().describe() : past.error().describe();
        return;
    }

    const orrery::SkyRequest request{.bodies = {body}, .aberration = aberrationFrom(controls)};
    const auto pastSky = observeSeries(observer, *past, request);
    const auto futureSky = observeSeries(observer, *future, request);
    if (!pastSky || !futureSky) {
        ribbons.error = pastSky ? futureSky.error().describe() : pastSky.error().describe();
        return;
    }

    for (const RibbonSlot& slot : orreryvis::ribbonSlots(halfSpan, halfSpan)) {
        // Offset zero is the present instant, where the real body is already
        // drawn. Skipping it by OFFSET rather than by index is the whole reason
        // this loop reads the way it does: after the merge, index zero is the far
        // past, and skipping that would drop a real ghost and leave a duplicate
        // sitting on the real body.
        if (slot.offset == 0) {
            continue;
        }

        const std::vector<orrery::SkySnapshot>& half = slot.fromPast ? *pastSky : *futureSky;
        if (slot.index >= half.size()) {
            continue;
        }
        const orrery::SkySnapshot& snapshot = half[slot.index];
        if (snapshot.bodies.empty() || !snapshot.bodies.front().horizon) {
            continue;
        }
        const orrery::Apparition& apparition = snapshot.bodies.front();

        const std::string stamp = snapshot.epoch.toUtc(0).value_or("?");
        const std::string date = stamp.substr(0, 10);  // the time is the same on all of them
        const std::string offsetLabel = orreryvis::formatOffset(slot.offset, unit);

        // Offset and date together: the offset says which side of now this is
        // without arithmetic, the date says which night to walk outside on.
        std::string label;
        if (orreryvis::shouldLabel(slot.offset, halfSpan, halfSpan, kMaximumGhostLabels)) {
            label = offsetLabel + "  " + date;
        }

        ribbons.ghosts.push_back(Ghost{
            .label = std::move(label),
            .offsetLabel = offsetLabel,
            .date = date,
            .body = apparition.body.naifName(),
            .horizon = toHorizon(*apparition.horizon),
            .colour = slot.fromPast ? pastColour : futureColour,
            .opacity = orreryvis::ghostOpacity(slot.offset, halfSpan),
            .angularDiameterDegrees = apparition.angularDiameterDegrees,
            .illuminatedFraction = apparition.illuminatedFraction,
        });
    }
}

/// Both ribbons. Recomputed independently of the instant's own snapshot, because
/// a year of weekly Sun samples is a hundred-odd ephemeris lookups.
Ribbons computeRibbons(const Controls& controls) {
    Ribbons ribbons;
    const orrery::Observer observer = observerFrom(controls);

    // The Sun first, so Moon ghosts draw over Sun ghosts where they cross.
    if (controls.showSunRibbon) {
        appendRibbon(ribbons, observer, controls, orrery::body::sun(), RibbonUnit::Weeks,
                     controls.sunRibbonWeeks, kSunGhostPast, kSunGhostFuture);
    }
    if (controls.showMoonRibbon) {
        appendRibbon(ribbons, observer, controls, orrery::body::moon(), RibbonUnit::Days,
                     controls.moonRibbonDays, kMoonGhostPast, kMoonGhostFuture);
    }
    return ribbons;
}

/// Prints the ribbons as text and opens no window.
///
/// Here so the ribbon can be checked against `orrery-server` the way the panel's
/// numbers were: two paths, one answer. Reading positions off a drawing is not
/// verification -- 0004 section 4 -- and ghosts, unlike the real bodies, are not
/// pickable under the crosshair. It also means the ribbon can be checked on a
/// machine with no window system.
void printRibbons(const Controls& controls) {
    const Ribbons ribbons = computeRibbons(controls);
    if (!ribbons.error.empty()) {
        std::cerr << "Failed to build the ribbons: " << ribbons.error << '\n';
        return;
    }

    std::printf("site %.4f, %.4f (east-positive)   clock %s UTC\n",
                static_cast<double>(controls.latitude), static_cast<double>(controls.longitude),
                controls.utc);
    std::printf("moon +/- %d civil days, sun +/- %d civil weeks, %zu ghosts\n\n",
                controls.moonRibbonDays, controls.sunRibbonWeeks, ribbons.ghosts.size());
    std::printf("%-6s %-7s %-12s %10s %10s %8s\n", "body", "offset", "date", "azimuth",
                "elevation", "illum");
    for (const Ghost& ghost : ribbons.ghosts) {
        std::printf("%-6s %-7s %-12s %10.4f %10.4f %8.3f\n", ghost.body.c_str(),
                    ghost.offsetLabel.c_str(), ghost.date.c_str(), ghost.horizon.azimuthDegrees,
                    ghost.horizon.elevationDegrees, ghost.illuminatedFraction);
    }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

Vector3 toWorld(Vec3 direction) {
    return Vector3{static_cast<float>(direction.x * kSkyRadius),
                   static_cast<float>(direction.y * kSkyRadius),
                   static_cast<float>(direction.z * kSkyRadius)};
}

struct Projected {
    Vector2 position{};
    bool visible = false;
};

/// Screen position for a sky direction.
///
/// The dot-product guard matters: GetWorldToScreen happily returns a finite
/// position for a point behind the camera, mirrored into view. Without this the
/// sky behind your head is drawn on top of the sky in front of it.
Projected project(Vec3 direction, Vec3 viewDirection, const Camera3D& camera) {
    if (orreryvis::dot(direction, viewDirection) <= 0.02) {
        return Projected{};
    }
    return Projected{GetWorldToScreen(toWorld(direction), camera), true};
}

/// Radius in pixels covering `angularDiameterDegrees` of sky at `direction`.
///
/// Measured by projecting a second point exactly that far away and taking the
/// distance, rather than by scaling the field of view. No small-angle assumption,
/// correct towards the edges of a wide view, and it uses the same projection the
/// object itself went through.
float screenRadiusForAngle(Vec3 direction, double angularDiameterDegrees, Vec3 viewDirection,
                           const Camera3D& camera) {
    const Projected centre = project(direction, viewDirection, camera);
    const Projected edge = project(orreryvis::offsetByAngle(direction, 0.5 * angularDiameterDegrees),
                                   viewDirection, camera);
    if (!centre.visible || !edge.visible) {
        return 0.0f;
    }
    const float dx = edge.position.x - centre.position.x;
    const float dy = edge.position.y - centre.position.y;
    return std::sqrt(dx * dx + dy * dy);
}

void drawSkyGrid(bool showBelowHorizon) {
    const int lowestElevation = showBelowHorizon ? -85 : 0;

    // Altitude circles. The horizon is the important one -- pillar §1 is about
    // standing on the ground, and a sign error anywhere in the frame chain shows
    // up instantly as objects on the wrong side of this line.
    for (int elevation = -60; elevation <= 60; elevation += 30) {
        if (elevation < lowestElevation) {
            continue;
        }
        const Color colour = (elevation == 0) ? kHorizonLine
                                              : ((elevation < 0) ? kGridBelow : kGrid);
        for (int azimuth = 0; azimuth < 360; azimuth += 2) {
            const Vec3 from = orreryvis::directionFromHorizon(
                {static_cast<double>(azimuth), static_cast<double>(elevation)});
            const Vec3 to = orreryvis::directionFromHorizon(
                {static_cast<double>(azimuth + 2), static_cast<double>(elevation)});
            DrawLine3D(toWorld(from), toWorld(to), colour);
        }
    }

    // Azimuth meridians.
    for (int azimuth = 0; azimuth < 360; azimuth += 30) {
        const bool isCardinal = (azimuth % 90 == 0);
        for (int elevation = lowestElevation; elevation < 85; elevation += 5) {
            const Color colour =
                (elevation < 0) ? kGridBelow : (isCardinal ? kMeridian : kGrid);
            const Vec3 from = orreryvis::directionFromHorizon(
                {static_cast<double>(azimuth), static_cast<double>(elevation)});
            const Vec3 to = orreryvis::directionFromHorizon(
                {static_cast<double>(azimuth), static_cast<double>(elevation + 5)});
            DrawLine3D(toWorld(from), toWorld(to), colour);
        }
    }

    // Cardinal ticks, drawn proud of the horizon so they read at a glance.
    for (int azimuth = 0; azimuth < 360; azimuth += 90) {
        const Vec3 from =
            orreryvis::directionFromHorizon({static_cast<double>(azimuth), -3.0});
        const Vec3 to = orreryvis::directionFromHorizon({static_cast<double>(azimuth), 6.0});
        DrawLine3D(toWorld(from), toWorld(to), kCardinal);
    }
}

float starRadius(double magnitude) {
    // Not photometric, just legible: Sirius a few pixels across, a magnitude-5
    // star a single pixel.
    const double radius = 0.55 * (5.6 - magnitude);
    return static_cast<float>(std::clamp(radius, 1.0, 4.0));
}

}  // namespace

int main(int argc, char** argv) {
    const auto kernelDirectory = orrery::defaultKernelDirectory();
    if (const auto loaded = orrery::loadKernels(kernelDirectory); !loaded) {
        std::cerr << "Failed to load kernels: " << loaded.error().describe() << '\n';
        return 1;
    }

    // orrery-visualizer --print-ribbon [latitude longitude utc [moonDays sunWeeks]]
    if (argc > 1 && std::strcmp(argv[1], "--print-ribbon") == 0) {
        Controls controls;
        if (argc > 2) {
            controls.latitude = std::strtof(argv[2], nullptr);
        }
        if (argc > 3) {
            controls.longitude = std::strtof(argv[3], nullptr);
        }
        if (argc > 4) {
            std::snprintf(controls.utc, sizeof(controls.utc), "%s", argv[4]);
        }
        if (argc > 5) {
            controls.moonRibbonDays = static_cast<int>(std::strtol(argv[5], nullptr, 10));
        }
        if (argc > 6) {
            controls.sunRibbonWeeks = static_cast<int>(std::strtol(argv[6], nullptr, 10));
        }
        printRibbons(controls);
        return 0;
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(kDefaultWidth, kDefaultHeight, "Orrery VR -- verification view");
    SetTargetFPS(60);

    GuiSetStyle(DEFAULT, TEXT_SIZE, 14);

    Controls controls;
    Controls previousControls = controls;
    Scene scene = computeScene(controls);
    Ribbons ribbons = computeRibbons(controls);

    // The camera's aim is held in the same units the sky API speaks, so the
    // read-out under the crosshair needs no conversion and cannot drift from what
    // the objects were placed by.
    Horizon aim{180.0, 20.0};  // due south, a little above the horizon
    float fieldOfView = 60.0f;
    bool editingUtc = false;

    while (!WindowShouldClose()) {
        const int width = GetScreenWidth();
        const int height = GetScreenHeight();
        const float panelX = static_cast<float>(width - kPanelWidth);

        // -- input ---------------------------------------------------------
        const Vector2 mouse = GetMousePosition();
        const bool mouseOverSky = mouse.x < panelX;

        if (mouseOverSky && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            // Grab-the-sky, as in a star atlas: the sky follows the cursor, so
            // dragging right turns the view left.
            const Vector2 delta = GetMouseDelta();
            const double sensitivity = 0.12 * static_cast<double>(fieldOfView) / 60.0;
            aim.azimuthDegrees =
                orreryvis::normaliseAzimuth(aim.azimuthDegrees - delta.x * sensitivity);
            aim.elevationDegrees =
                orreryvis::clampCameraElevation(aim.elevationDegrees + delta.y * sensitivity);
        }

        if (!editingUtc) {
            const double keyStep = 60.0 * static_cast<double>(GetFrameTime()) *
                                   static_cast<double>(fieldOfView) / 60.0;
            if (IsKeyDown(KEY_LEFT)) {
                aim.azimuthDegrees = orreryvis::normaliseAzimuth(aim.azimuthDegrees - keyStep);
            }
            if (IsKeyDown(KEY_RIGHT)) {
                aim.azimuthDegrees = orreryvis::normaliseAzimuth(aim.azimuthDegrees + keyStep);
            }
            if (IsKeyDown(KEY_UP)) {
                aim.elevationDegrees =
                    orreryvis::clampCameraElevation(aim.elevationDegrees + keyStep);
            }
            if (IsKeyDown(KEY_DOWN)) {
                aim.elevationDegrees =
                    orreryvis::clampCameraElevation(aim.elevationDegrees - keyStep);
            }
            if (IsKeyPressed(KEY_R)) {
                aim = Horizon{180.0, 20.0};
                fieldOfView = 60.0f;
            }
        }

        if (mouseOverSky) {
            fieldOfView = std::clamp(fieldOfView - GetMouseWheelMove() * 4.0f, 2.0f, 110.0f);
        }

        // -- camera --------------------------------------------------------
        const Vec3 viewDirection = orreryvis::directionFromHorizon(aim);
        Camera3D camera{};
        camera.position = Vector3{0.0f, 0.0f, 0.0f};
        camera.target = toWorld(viewDirection);
        camera.up = Vector3{0.0f, 1.0f, 0.0f};
        camera.fovy = fieldOfView;
        camera.projection = CAMERA_PERSPECTIVE;

        // -- draw ----------------------------------------------------------
        BeginDrawing();
        ClearBackground(kBackground);

        if (controls.showGrid) {
            BeginMode3D(camera);
            drawSkyGrid(controls.showBelowHorizon);
            EndMode3D();
        }

        // Cardinal labels, in 2D so they always face the viewer.
        // Spelled out with the azimuth beside them. raylib's default font renders a
        // bare "S" almost identically to "5", and on an instrument whose whole
        // purpose is reading numbers off the sky, an ambiguous label is a defect.
        const char* cardinalNames[] = {"N 0", "E 90", "S 180", "W 270"};
        for (int index = 0; index < 4; ++index) {
            const Vec3 direction =
                orreryvis::directionFromHorizon({static_cast<double>(index) * 90.0, 8.0});
            const Projected mark = project(direction, viewDirection, camera);
            if (mark.visible) {
                const int textWidth = MeasureText(cardinalNames[index], 18);
                DrawText(cardinalNames[index], static_cast<int>(mark.position.x) - textWidth / 2,
                         static_cast<int>(mark.position.y) - 9, 18, kCardinal);
            }
        }

        // The ribbons first, so the real Sun and Moon draw over their own echoes.
        // The present instant is already absent from this list -- it is skipped by
        // offset where the ribbon is built, not by index here.
        for (const Ghost& ghost : ribbons.ghosts) {
            if (!controls.showBelowHorizon && ghost.horizon.elevationDegrees < 0.0) {
                continue;
            }
            const Vec3 direction = orreryvis::directionFromHorizon(ghost.horizon);
            const Projected spot = project(direction, viewDirection, camera);
            if (!spot.visible) {
                continue;
            }

            double opacity = ghost.opacity;
            if (ghost.horizon.elevationDegrees < 0.0) {
                opacity *= 0.45;  // underground, as the real bodies are dimmed
            }
            const Color colour{ghost.colour.r, ghost.colour.g, ghost.colour.b,
                               static_cast<unsigned char>(235.0 * opacity)};

            if (ghost.body == "SUN") {
                // Sun ghosts are discs at the same scaled diameter as the real Sun,
                // because the knot they form IS the lesson: a day apart they
                // overlap, a week apart they barely separate. Rings would read as a
                // string of beads and overstate the motion.
                const double scale =
                    controls.exaggerateDiscs ? static_cast<double>(controls.discScale) : 1.0;
                const float radius = std::max(
                    2.0f, screenRadiusForAngle(direction, ghost.angularDiameterDegrees * scale,
                                               viewDirection, camera));
                DrawCircleV(spot.position, radius, Color{colour.r, colour.g, colour.b,
                                                         static_cast<unsigned char>(colour.a / 3)});
                DrawCircleLinesV(spot.position, radius, colour);
            } else {
                DrawCircleLinesV(spot.position, 7.0f, colour);
            }

            if (!ghost.label.empty()) {
                DrawText(ghost.label.c_str(), static_cast<int>(spot.position.x) + 10,
                         static_cast<int>(spot.position.y) - 6, 12, colour);
            }
        }

        // Stars, then bodies on top.
        const Drawable* sun = nullptr;
        const Drawable* moon = nullptr;
        const Drawable* nearest = nullptr;
        double nearestSeparation = 1000.0;

        for (const Drawable& object : scene.objects) {
            if (object.label == "SUN") {
                sun = &object;
            } else if (object.label == "MOON") {
                moon = &object;
            }

            const double separation = orreryvis::angularSeparationDegrees(aim, object.horizon);
            if (separation < nearestSeparation) {
                nearestSeparation = separation;
                nearest = &object;
            }

            if (!controls.showBelowHorizon && object.horizon.elevationDegrees < 0.0) {
                continue;
            }
            const Vec3 direction = orreryvis::directionFromHorizon(object.horizon);
            const Projected spot = project(direction, viewDirection, camera);
            if (!spot.visible) {
                continue;
            }

            const bool belowHorizon = object.horizon.elevationDegrees < 0.0;

            if (object.isStar) {
                const Color colour = belowHorizon ? Color{kStar.r, kStar.g, kStar.b, 70} : kStar;
                DrawCircleV(spot.position, starRadius(object.magnitude), colour);
                if (object.magnitude < 1.6) {
                    DrawText(object.label.c_str(), static_cast<int>(spot.position.x) + 7,
                             static_cast<int>(spot.position.y) - 5, 12,
                             Color{kStar.r, kStar.g, kStar.b,
                                   static_cast<unsigned char>(belowHorizon ? 70 : 150)});
                }
                continue;
            }

            const double scale =
                controls.exaggerateDiscs ? static_cast<double>(controls.discScale) : 1.0;
            const float radius = std::max(
                2.0f, screenRadiusForAngle(direction, object.angularDiameterDegrees * scale,
                                           viewDirection, camera));

            Color base = (object.label == "SUN") ? kSunColour : kMoonColour;
            if (belowHorizon) {
                base.a = 80;
            }
            // Brightness carries the illuminated fraction. A crescent and a full
            // Moon are the same size and very different things, and the number
            // beside it should have a visible counterpart.
            if (object.label == "MOON") {
                const double lit = 0.18 + 0.82 * object.illuminatedFraction;
                base.r = static_cast<unsigned char>(static_cast<double>(base.r) * lit);
                base.g = static_cast<unsigned char>(static_cast<double>(base.g) * lit);
                base.b = static_cast<unsigned char>(static_cast<double>(base.b) * lit);
            }
            DrawCircleV(spot.position, radius, base);
            DrawCircleLinesV(spot.position, radius,
                             (object.label == "SUN") ? kSunColour : kMoonColour);
            DrawText(object.label.c_str(), static_cast<int>(spot.position.x + radius) + 6,
                     static_cast<int>(spot.position.y) - 6, 14,
                     (object.label == "SUN") ? kSunColour : kMoonColour);
        }

        // Which way the crescent points. This is real information and a thing
        // people routinely get wrong: the lit limb faces the Sun, wherever the Sun
        // happens to be, including when it is below the horizon.
        if (sun != nullptr && moon != nullptr) {
            const Projected sunSpot =
                project(orreryvis::directionFromHorizon(sun->horizon), viewDirection, camera);
            const Projected moonSpot =
                project(orreryvis::directionFromHorizon(moon->horizon), viewDirection, camera);
            if (sunSpot.visible && moonSpot.visible) {
                const float dx = sunSpot.position.x - moonSpot.position.x;
                const float dy = sunSpot.position.y - moonSpot.position.y;
                const float distance = std::sqrt(dx * dx + dy * dy);
                if (distance > 1.0f) {
                    const Vector2 tip{moonSpot.position.x + dx / distance * 26.0f,
                                      moonSpot.position.y + dy / distance * 26.0f};
                    DrawLineV(moonSpot.position, tip, Color{kSunColour.r, kSunColour.g,
                                                            kSunColour.b, 140});
                }
            }
        }

        // Crosshair, at the centre of the window.
        const Vector2 centre{static_cast<float>(width) * 0.5f, static_cast<float>(height) * 0.5f};
        DrawLineV({centre.x - 9.0f, centre.y}, {centre.x - 3.0f, centre.y}, kReadout);
        DrawLineV({centre.x + 3.0f, centre.y}, {centre.x + 9.0f, centre.y}, kReadout);
        DrawLineV({centre.x, centre.y - 9.0f}, {centre.x, centre.y - 3.0f}, kReadout);
        DrawLineV({centre.x, centre.y + 3.0f}, {centre.x, centre.y + 9.0f}, kReadout);
        DrawText(TextFormat("az %7.3f   el %7.3f   fov %.1f", aim.azimuthDegrees,
                            aim.elevationDegrees, static_cast<double>(fieldOfView)),
                 static_cast<int>(centre.x) - 110, static_cast<int>(centre.y) + 30, 14, kReadout);

        // -- panel ---------------------------------------------------------
        DrawRectangle(static_cast<int>(panelX), 0, kPanelWidth, height,
                      Color{14, 16, 22, 245});
        DrawLine(static_cast<int>(panelX), 0, static_cast<int>(panelX), height, kMeridian);

        float cursorY = 12.0f;
        const float left = panelX + 12.0f;
        const float fieldWidth = static_cast<float>(kPanelWidth) - 24.0f;
        const auto row = [&](float rowHeight) {
            const Rectangle bounds{left, cursorY, fieldWidth, rowHeight};
            cursorY += rowHeight + 6.0f;
            return bounds;
        };

        GuiLabel(row(18.0f), "OBSERVER");
        GuiLabel(row(16.0f), TextFormat("latitude  %+9.4f", static_cast<double>(controls.latitude)));
        GuiSliderBar(row(16.0f), nullptr, nullptr, &controls.latitude, -90.0f, 90.0f);
        GuiLabel(row(16.0f),
                 TextFormat("longitude %+9.4f  (east +)", static_cast<double>(controls.longitude)));
        GuiSliderBar(row(16.0f), nullptr, nullptr, &controls.longitude, -180.0f, 180.0f);

        GuiLabel(row(16.0f), "UTC  (click to edit, enter to accept)");
        if (GuiTextBox(row(24.0f), controls.utc, static_cast<int>(sizeof(controls.utc)),
                       editingUtc)) {
            editingUtc = !editingUtc;
        }

        {
            const Rectangle buttons = row(24.0f);
            const float buttonWidth = (buttons.width - 9.0f) / 4.0f;
            const auto stepHours = [&](double hours) {
                if (const auto epoch = orrery::Epoch::fromUtc(controls.utc)) {
                    const orrery::Epoch moved = orrery::Epoch::fromTdbSecondsPastJ2000(
                        epoch->tdbSecondsPastJ2000() + hours * 3600.0);
                    if (const auto text = moved.toUtc(0)) {
                        std::snprintf(controls.utc, sizeof(controls.utc), "%s", text->c_str());
                    }
                }
            };
            // A civil day, not 86 400 seconds: "the same time tomorrow" is a
            // calendar question, and dailySeries answers it in the calendar.
            const auto stepDays = [&](int days) {
                const auto series = orrery::dailySeries(controls.utc, (days < 0) ? -2 : 2);
                if (series && series->size() == 2) {
                    if (const auto text = series->back().toUtc(0)) {
                        std::snprintf(controls.utc, sizeof(controls.utc), "%s", text->c_str());
                    }
                }
            };
            if (GuiButton({buttons.x, buttons.y, buttonWidth, buttons.height}, "-1 d")) {
                stepDays(-1);
            }
            if (GuiButton({buttons.x + buttonWidth + 3.0f, buttons.y, buttonWidth, buttons.height},
                          "-1 h")) {
                stepHours(-1.0);
            }
            if (GuiButton({buttons.x + 2.0f * (buttonWidth + 3.0f), buttons.y, buttonWidth,
                           buttons.height},
                          "+1 h")) {
                stepHours(1.0);
            }
            if (GuiButton({buttons.x + 3.0f * (buttonWidth + 3.0f), buttons.y, buttonWidth,
                           buttons.height},
                          "+1 d")) {
                stepDays(1);
            }
        }

        GuiLine(row(14.0f), nullptr);
        GuiLabel(row(18.0f), "SKY");
        GuiLabel(row(16.0f), TextFormat("stars to magnitude %.1f",
                                        static_cast<double>(controls.starMagnitudeLimit)));
        GuiSliderBar(row(16.0f), nullptr, nullptr, &controls.starMagnitudeLimit, -1.5f, 6.0f);
        GuiCheckBox({left, cursorY, 16.0f, 16.0f}, "horizon grid", &controls.showGrid);
        cursorY += 22.0f;
        GuiCheckBox({left, cursorY, 16.0f, 16.0f}, "show what is below the horizon",
                    &controls.showBelowHorizon);
        cursorY += 22.0f;
        GuiCheckBox({left, cursorY, 16.0f, 16.0f}, "apparent place (LT+S)", &controls.apparent);
        cursorY += 22.0f;
        GuiCheckBox({left, cursorY, 16.0f, 16.0f}, "exaggerate discs", &controls.exaggerateDiscs);
        cursorY += 22.0f;
        GuiLabel(row(16.0f),
                 TextFormat("disc scale x%.1f", static_cast<double>(controls.discScale)));
        GuiSliderBar(row(16.0f), nullptr, nullptr, &controls.discScale, 1.0f, 30.0f);

        GuiLine(row(14.0f), nullptr);
        GuiLabel(row(18.0f), "TIME RIBBON");
        GuiLabel(row(16.0f), "same clock time, civil days either way");
        GuiCheckBox({left, cursorY, 16.0f, 16.0f}, "moon ghosts", &controls.showMoonRibbon);
        cursorY += 22.0f;
        GuiLabel(row(16.0f), TextFormat("moon  +/- %d days", controls.moonRibbonDays));
        GuiSpinner(row(24.0f), nullptr, &controls.moonRibbonDays, 0, 30, false);
        GuiCheckBox({left, cursorY, 16.0f, 16.0f}, "sun ghosts", &controls.showSunRibbon);
        cursorY += 22.0f;
        // Weeks, not days: a day of Sun ghosts is one dot. 52 either way is two
        // full analemmas, which is the point at which the shape is unmistakable.
        GuiLabel(row(16.0f), TextFormat("sun   +/- %d weeks", controls.sunRibbonWeeks));
        GuiSpinner(row(24.0f), nullptr, &controls.sunRibbonWeeks, 0, 52, false);

        GuiLine(row(14.0f), nullptr);
        GuiLabel(row(18.0f), "UNDER THE CROSSHAIR");
        if (nearest != nullptr && nearestSeparation < 15.0) {
            // One line at a time, each drawn before the next is formatted.
            // raylib's TextFormat hands back a pointer into a small ring of static
            // buffers, so holding several results at once silently overwrites the
            // earliest -- which is exactly what an array of them does.
            const auto readout = [&](const char* line) {
                DrawText(line, static_cast<int>(left), static_cast<int>(cursorY), 14, kReadout);
                cursorY += 16.0f;
            };

            DrawText(nearest->label.c_str(), static_cast<int>(left), static_cast<int>(cursorY),
                     16, kReadout);
            cursorY += 20.0f;

            readout(TextFormat("  %8.4f deg away", nearestSeparation));
            readout(TextFormat("  az  %10.4f", nearest->horizon.azimuthDegrees));
            readout(TextFormat("  el  %10.4f", nearest->horizon.elevationDegrees));
            readout(TextFormat("  RA  %10.4f", nearest->equatorial.rightAscensionDegrees));
            readout(TextFormat("  Dec %10.4f", nearest->equatorial.declinationDegrees));

            if (nearest->isStar) {
                readout(TextFormat("  mag %10.2f", nearest->magnitude));
            } else {
                readout(TextFormat("  range %12.1f km", nearest->rangeKm));
                readout(TextFormat("  diameter %8.4f deg", nearest->angularDiameterDegrees));
                readout(TextFormat("  illuminated %6.3f", nearest->illuminatedFraction));
            }
        } else {
            DrawText("  (nothing within 15 deg)", static_cast<int>(left),
                     static_cast<int>(cursorY), 14, kMeridian);
            cursorY += 20.0f;
        }

        // Status: the epoch the library actually used, which is not necessarily
        // the text in the box -- SPICE accepts a great many formats and
        // normalises them.
        DrawText(TextFormat("epoch  %s UTC", scene.epochUtc.c_str()), static_cast<int>(panelX) + 12,
                 height - 42, 14, kReadout);
        DrawText(TextFormat("%zu objects, %zu ghosts", scene.objects.size(), ribbons.ghosts.size()),
                 static_cast<int>(panelX) + 12, height - 24, 14, kMeridian);

        const std::string& error = scene.error.empty() ? ribbons.error : scene.error;
        if (!error.empty()) {
            DrawRectangle(0, height - 26, width - kPanelWidth, 26, Color{40, 12, 12, 230});
            DrawText(error.c_str(), 10, height - 20, 14, kWarning);
        }

        EndDrawing();

        // -- recompute -----------------------------------------------------
        // Two caches, asked separately. The ribbons are much the more expensive of
        // the two -- a year of weekly Sun samples is a hundred-odd lookups -- and
        // nothing about the star magnitude limit can change them.
        const bool skyStale = skyInputsDiffer(controls, previousControls);
        const bool ribbonsStale = ribbonInputsDiffer(controls, previousControls);
        if (skyStale) {
            scene = computeScene(controls);
        }
        if (ribbonsStale) {
            ribbons = computeRibbons(controls);
        }
        if (skyStale || ribbonsStale) {
            previousControls = controls;
        }
    }

    CloseWindow();
    return 0;
}
