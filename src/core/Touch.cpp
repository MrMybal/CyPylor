// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "core/Insight.h"
#include "cypylor/devices/Touch.h"

#include <cyskalyr/core/Angle.h>
#include <cyskalyr/core/Math.h>
#include <cyskalyr/core/Scalar.h>
#include <cyskalyr/linear/Vec2.h>

namespace cypylor {

namespace {
// Touch positions are normalized screen coordinates (y down), not world coordinates: no frame or
// unit conversion here.
} // namespace

GestureRecognizer::GestureRecognizer(const GestureConfig& config) noexcept : config_(config) {}

void GestureRecognizer::reset() noexcept {
    touches_ = {};
    trackers_ = {};
    eventCount_ = 0;
    time_ = 0.0;
    lastTapTime_ = -1.0e9;
    lastTapPosition_ = {};
    prevPinchDistance_ = 0.0f;
    prevPinchAngle_ = 0.0f;
    pinchActive_ = false;
    sequence_ = 0;
    order_ = {};
}

void GestureRecognizer::emit(const GestureEvent& event) noexcept {
    if (eventCount_ < events_.size()) {
        events_[eventCount_++] = event;
    }
}

void GestureRecognizer::endDrag(int index) noexcept {
    Tracker& tr = trackers_[index];
    if (!tr.dragging) {
        return;
    }
    tr.dragging = false;
    GestureEvent e;
    e.type = GestureType::Drag;
    e.phase = GesturePhase::Ended;
    e.fingerCount = 1;
    e.position = touches_[index].position;
    e.delta = e.position - tr.framePosition;
    emit(e);
}

int GestureRecognizer::findTouch(std::uint32_t fingerId) const noexcept {
    for (int i = 0; i < kMaxTouches; ++i) {
        if (touches_[i].active && touches_[i].fingerId == fingerId) {
            return i;
        }
    }
    return -1;
}

std::uint8_t GestureRecognizer::activeTouchCount() const noexcept {
    std::uint8_t n = 0;
    for (const auto& t : touches_) {
        n += t.active ? 1 : 0;
    }
    return n;
}

bool GestureRecognizer::primaryPosition(cyskalyr::Vec2& out) const noexcept {
    int best = -1;
    for (int i = 0; i < kMaxTouches; ++i) {
        if (touches_[i].active && (best < 0 || order_[i] < order_[best])) {
            best = i;
        }
    }
    if (best < 0) {
        return false;
    }
    out = touches_[best].position;
    return true;
}

void GestureRecognizer::beginFrame(float dt) noexcept {
    time_ += static_cast<double>(dt);
    eventCount_ = 0;
    for (int i = 0; i < kMaxTouches; ++i) {
        trackers_[i].framePosition = touches_[i].position;
    }
}

void GestureRecognizer::onTouch(TouchPhase phase, std::uint32_t fingerId, float x, float y,
                                float pressure) noexcept {
    int index = findTouch(fingerId);
    const cyskalyr::Vec2 pos{x, y};

    if (phase == TouchPhase::Down) {
        if (index < 0) {
            for (int i = 0; i < kMaxTouches; ++i) {
                if (!touches_[i].active) {
                    index = i;
                    break;
                }
            }
        }
        if (index < 0) {
            return; // more than kMaxTouches fingers: ignored
        }
        endDrag(index); // the same finger again: its Up was lost
        TouchPoint& t = touches_[index];
        t = TouchPoint{fingerId, pos, pos, pressure, true};
        trackers_[index] = Tracker{};
        trackers_[index].startTime = time_;
        trackers_[index].framePosition = pos;
        order_[index] = ++sequence_;
        if (activeTouchCount() >= 2) {
            for (int i = 0; i < kMaxTouches; ++i) {
                if (touches_[i].active) {
                    endDrag(i); // a drag is a one-finger gesture
                    trackers_[i].multiFinger = true;
                }
            }
        }
        return;
    }

    if (index < 0) {
        return;
    }
    TouchPoint& t = touches_[index];
    Tracker& tr = trackers_[index];
    t.position = pos;
    t.pressure = pressure;
    if (cyskalyr::distance(pos, t.startPosition) > config_.tapMaxMovement) {
        tr.moved = true;
    }

    if (phase == TouchPhase::Move) {
        return;
    }

    // Up / Cancel
    const float duration = static_cast<float>(time_ - tr.startTime);
    endDrag(index);
    if (phase == TouchPhase::Up && !tr.multiFinger) {
        const cyskalyr::Vec2 delta = pos - t.startPosition;
        const float dist = cyskalyr::distance(pos, t.startPosition);
        if (!tr.moved && !tr.longPressFired && duration <= config_.tapMaxDuration + 1.0e-5f) {
            GestureEvent e;
            e.type = GestureType::Tap;
            e.fingerCount = 1;
            e.position = pos;
            emit(e);
            if (time_ - lastTapTime_ <= static_cast<double>(config_.doubleTapWindow) + 1.0e-5 &&
                cyskalyr::distance(pos, lastTapPosition_) <= config_.doubleTapMaxDistance) {
                GestureEvent d = e;
                d.type = GestureType::DoubleTap;
                emit(d);
                lastTapTime_ = -1.0e9;
            } else {
                lastTapTime_ = time_;
                lastTapPosition_ = pos;
            }
        } else if (dist >= config_.swipeMinDistance &&
                   duration <= config_.swipeMaxDuration + 1.0e-5f) {
            GestureEvent e;
            e.type = GestureType::Swipe;
            e.fingerCount = 1;
            e.position = pos;
            e.delta = delta;
            if (cyskalyr::abs(delta.x) >= cyskalyr::abs(delta.y)) {
                e.direction = delta.x >= 0.0f ? SwipeDirection::Right : SwipeDirection::Left;
            } else {
                e.direction = delta.y >= 0.0f ? SwipeDirection::Down : SwipeDirection::Up;
            }
            emit(e);
        }
    }
    t.active = false;
    tr = Tracker{};
    if (activeTouchCount() < 2) {
        pinchActive_ = false;
    }
}

void GestureRecognizer::endFrame() noexcept {
    CYPYLOR_SCOPE("CyPylor::GestureRecognizer::endFrame");
    int twoFingers[2] = {-1, -1};
    int active = 0;
    for (int i = 0; i < kMaxTouches; ++i) {
        if (!touches_[i].active) {
            continue;
        }
        if (active < 2) {
            twoFingers[active] = i;
        }
        ++active;
        TouchPoint& t = touches_[i];
        Tracker& tr = trackers_[i];
        const float duration = static_cast<float>(time_ - tr.startTime);

        if (!tr.multiFinger && !tr.moved && !tr.longPressFired &&
            duration + 1.0e-5f >= config_.longPressDuration) {
            tr.longPressFired = true;
            GestureEvent e;
            e.type = GestureType::LongPress;
            e.fingerCount = 1;
            e.position = t.position;
            emit(e);
        }

        if (!tr.multiFinger && cyskalyr::distance(t.position, t.startPosition) >= config_.dragMinDistance) {
            const cyskalyr::Vec2 delta = t.position - tr.framePosition;
            if (!tr.dragging) {
                tr.dragging = true;
                GestureEvent e;
                e.type = GestureType::Drag;
                e.phase = GesturePhase::Began;
                e.fingerCount = 1;
                e.position = t.position;
                e.delta = t.position - t.startPosition;
                emit(e);
            } else if (delta.x != 0.0f || delta.y != 0.0f) {
                GestureEvent e;
                e.type = GestureType::Drag;
                e.phase = GesturePhase::Changed;
                e.fingerCount = 1;
                e.position = t.position;
                e.delta = delta;
                emit(e);
            }
        }
    }

    if (active == 2) {
        const cyskalyr::Vec2 a = touches_[twoFingers[0]].position;
        const cyskalyr::Vec2 b = touches_[twoFingers[1]].position;
        const float dist = cyskalyr::distance(a, b);
        const float angle = cyskalyr::atan2(-(b.y - a.y), b.x - a.x); // screen y is down
        const cyskalyr::Vec2 center = (a + b) * 0.5f;
        if (pinchActive_ && prevPinchDistance_ > 0.0f && dist > 0.0f) {
            const float scale = dist / prevPinchDistance_;
            if (cyskalyr::abs(scale - 1.0f) >= config_.pinchMinScaleDelta) {
                GestureEvent e;
                e.type = GestureType::Pinch;
                e.phase = GesturePhase::Changed;
                e.fingerCount = 2;
                e.position = center;
                e.scale = scale;
                emit(e);
            }
            const float rot = cyskalyr::deltaAngle(prevPinchAngle_, angle); // in (-pi, pi]
            if (cyskalyr::abs(rot) >= config_.rotateMinAngle) {
                GestureEvent e;
                e.type = GestureType::Rotate;
                e.phase = GesturePhase::Changed;
                e.fingerCount = 2;
                e.position = center;
                e.rotation = rot;
                emit(e);
            }
        }
        pinchActive_ = true;
        prevPinchDistance_ = dist;
        prevPinchAngle_ = angle;
    } else {
        pinchActive_ = false;
    }
}

const char* gestureTypeName(GestureType type) noexcept {
    switch (type) {
    case GestureType::None: return "None";
    case GestureType::Tap: return "Tap";
    case GestureType::DoubleTap: return "DoubleTap";
    case GestureType::LongPress: return "LongPress";
    case GestureType::Swipe: return "Swipe";
    case GestureType::Drag: return "Drag";
    case GestureType::Pinch: return "Pinch";
    case GestureType::Rotate: return "Rotate";
    case GestureType::Count: break;
    }
    return "Unknown";
}

} // namespace cypylor
