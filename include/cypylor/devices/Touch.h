// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#pragma once

#include "cypylor/core/Types.h"

#include <array>
#include <cstdint>
#include <span>

namespace cypylor {

inline constexpr std::uint8_t kMaxTouches = 10;
inline constexpr std::uint8_t kMaxGesturesPerFrame = 16;

enum class TouchPhase : std::uint8_t { Down = 0, Move, Up, Cancel };

struct TouchPoint {
    std::uint32_t fingerId = 0;
    cyskalyr::Vec2 position{}; ///< normalized [0, 1] (x right, y down)
    cyskalyr::Vec2 startPosition{};
    float pressure = 0.0f;
    bool active = false;
};

enum class GestureType : std::uint8_t {
    None = 0,
    Tap,
    DoubleTap,
    LongPress,
    Swipe,
    Drag,
    Pinch,
    Rotate,
    Count
};

/// Drag: Began, then Changed, then always one Ended (finger up, second finger down, cancel).
enum class GesturePhase : std::uint8_t { Instant = 0, Began, Changed, Ended };

enum class SwipeDirection : std::uint8_t { None = 0, Left, Right, Up, Down };

struct GestureEvent {
    GestureType type = GestureType::None;
    GesturePhase phase = GesturePhase::Instant;
    SwipeDirection direction = SwipeDirection::None;
    std::uint8_t fingerCount = 0;
    cyskalyr::Vec2 position{}; ///< gesture centroid (normalized)
    cyskalyr::Vec2 delta{};    ///< Drag: motion this frame; Swipe: total displacement
    float scale = 1.0f;  ///< Pinch: distance ratio this frame (>1 = spread)
    float rotation = 0;  ///< Rotate: radians this frame (+ = counter-clockwise on screen)
};

/// Thresholds in normalized screen units and seconds.
struct GestureConfig {
    float tapMaxDuration = 0.25f;
    float tapMaxMovement = 0.02f;
    float doubleTapWindow = 0.30f;
    float doubleTapMaxDistance = 0.05f;
    float longPressDuration = 0.50f;
    float swipeMinDistance = 0.10f;
    float swipeMaxDuration = 0.50f;
    float dragMinDistance = 0.02f;
    float pinchMinScaleDelta = 0.001f;
    float rotateMinAngle = 0.001f;
};

/// Deterministic, allocation-free multi-touch gesture recognizer (Tap, DoubleTap, LongPress,
/// Swipe, Drag, Pinch, Rotate). Timing uses the fixed simulation clock (sum of `dt`), never the
/// wall clock, so recorded replays reproduce gestures bit-exactly.
class GestureRecognizer {
public:
    explicit GestureRecognizer(const GestureConfig& config = {}) noexcept;

    void setConfig(const GestureConfig& config) noexcept { config_ = config; }
    [[nodiscard]] const GestureConfig& config() const noexcept { return config_; }

    void reset() noexcept;

    /// Starts a frame: advances the clock by dt and clears last frame's gestures.
    void beginFrame(float dt) noexcept;
    void onTouch(TouchPhase phase, std::uint32_t fingerId, float x, float y,
                 float pressure) noexcept;
    /// Finishes a frame: long press timers, drag, pinch and rotate evaluation.
    void endFrame() noexcept;

    [[nodiscard]] std::span<const GestureEvent> events() const noexcept {
        return {events_.data(), eventCount_};
    }
    [[nodiscard]] std::uint8_t activeTouchCount() const noexcept;
    [[nodiscard]] std::span<const TouchPoint> touches() const noexcept { return touches_; }
    /// Position of the oldest active touch, or {} if none.
    [[nodiscard]] bool primaryPosition(cyskalyr::Vec2& out) const noexcept;
    [[nodiscard]] double time() const noexcept { return time_; }

private:
    struct Tracker {
        double startTime = 0.0;
        cyskalyr::Vec2 framePosition{}; ///< position at the start of the frame (drag delta)
        bool moved = false;
        bool longPressFired = false;
        bool dragging = false;
        bool multiFinger = false;
    };

    void emit(const GestureEvent& event) noexcept;
    void endDrag(int index) noexcept; ///< emits Drag Ended if this touch is dragging
    int findTouch(std::uint32_t fingerId) const noexcept;

    GestureConfig config_;
    std::array<TouchPoint, kMaxTouches> touches_{};
    std::array<Tracker, kMaxTouches> trackers_{};
    std::array<GestureEvent, kMaxGesturesPerFrame> events_{};
    std::size_t eventCount_ = 0;
    double time_ = 0.0;
    double lastTapTime_ = -1.0e9;
    cyskalyr::Vec2 lastTapPosition_{};
    float prevPinchDistance_ = 0.0f;
    float prevPinchAngle_ = 0.0f;
    bool pinchActive_ = false;
    std::uint64_t sequence_ = 0;
    std::array<std::uint64_t, kMaxTouches> order_{};
};

const char* gestureTypeName(GestureType type) noexcept;

} // namespace cypylor
