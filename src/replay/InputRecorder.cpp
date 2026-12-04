// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "core/Insight.h"
#include "cypylor/replay/InputRecorder.h"
#include "cypylor/core/Hash.h"
#include "cypylor/core/Version.h"

#include <bit>
#include <cstring>

namespace cypylor {

namespace {

constexpr char kReplayMagic[4] = {'C', 'Y', 'P', 'R'};

void put(std::vector<std::uint8_t>& out, std::uint64_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) {
        out.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFFu));
    }
}

struct Cursor {
    std::span<const std::uint8_t> data;
    std::size_t pos = 0;
    bool ok = true;

    std::uint64_t get(int bytes) noexcept {
        if (!ok || pos + static_cast<std::size_t>(bytes) > data.size()) {
            ok = false;
            return 0;
        }
        std::uint64_t v = 0;
        for (int i = 0; i < bytes; ++i) {
            v |= static_cast<std::uint64_t>(data[pos + static_cast<std::size_t>(i)]) << (8 * i);
        }
        pos += static_cast<std::size_t>(bytes);
        return v;
    }
};

} // namespace

Status InputRecording::save(std::vector<std::uint8_t>& out) const {
    CYPYLOR_SCOPE("CyPylor::InputRecording::save");
    out.clear();
    out.reserve(16 + ticks.size() * 28 + events.size() * 24);
    for (char c : kReplayMagic) {
        out.push_back(static_cast<std::uint8_t>(c));
    }
    put(out, kReplayFormatVersion, 2);
    put(out, ticks.size(), 4);
    put(out, events.size(), 4);
    for (const Tick& t : ticks) {
        put(out, t.tickIndex, 8);
        put(out, std::bit_cast<std::uint32_t>(t.dt), 4);
        put(out, t.firstEvent, 4);
        put(out, t.eventCount, 4);
        put(out, t.stateHash, 8);
    }
    for (const RawInputEvent& e : events) {
        put(out, static_cast<std::uint8_t>(e.type), 1);
        put(out, e.flags, 1);
        put(out, e.code, 2);
        put(out, e.device.value, 4);
        put(out, e.aux, 4);
        for (float f : e.v) {
            put(out, std::bit_cast<std::uint32_t>(f), 4);
        }
    }
    put(out, crc32(out.data(), out.size()), 4);
    return Status::ok();
}

Status InputRecording::load(std::span<const std::uint8_t> data) {
    CYPYLOR_SCOPE("CyPylor::InputRecording::load");
    if (data.size() < 4 + 2 + 4 + 4 + 4 || std::memcmp(data.data(), kReplayMagic, 4) != 0) {
        return Status{StatusCode::ParseError, "not a CYPR replay"};
    }
    const std::size_t body = data.size() - 4;
    Cursor tail{data, body};
    if (static_cast<std::uint32_t>(tail.get(4)) != crc32(data.data(), body)) {
        return Status{StatusCode::ChecksumMismatch, "replay corrupted"};
    }
    Cursor c{data.first(body), 4};
    const std::uint64_t version = c.get(2);
    if (version == 1) {
        return Status{StatusCode::VersionMismatch,
                      "replay format 1 (CyPylor 0.1: SDL / OpenXR axes, metres) is no longer supported: "
                      "record it again with this version"};
    }
    if (version != kReplayFormatVersion) {
        return Status{StatusCode::VersionMismatch, "unsupported replay version"};
    }
    const auto tickCount = static_cast<std::size_t>(c.get(4));
    const auto eventCount = static_cast<std::size_t>(c.get(4));
    if (!c.ok || 14 + tickCount * 28 + eventCount * 24 != body) {
        return Status{StatusCode::ParseError, "replay size mismatch"};
    }
    InputRecording r;
    r.ticks.resize(tickCount);
    r.events.resize(eventCount);
    for (Tick& t : r.ticks) {
        t.tickIndex = c.get(8);
        t.dt = std::bit_cast<float>(static_cast<std::uint32_t>(c.get(4)));
        t.firstEvent = static_cast<std::uint32_t>(c.get(4));
        t.eventCount = static_cast<std::uint32_t>(c.get(4));
        t.stateHash = c.get(8);
        if (static_cast<std::size_t>(t.firstEvent) + t.eventCount > eventCount) {
            return Status{StatusCode::ParseError, "tick references missing events"};
        }
    }
    for (RawInputEvent& e : r.events) {
        const auto type = static_cast<std::uint8_t>(c.get(1));
        if (type >= static_cast<std::uint8_t>(RawEventType::Count)) {
            return Status{StatusCode::ParseError, "invalid event type"};
        }
        e.type = static_cast<RawEventType>(type);
        e.flags = static_cast<std::uint8_t>(c.get(1));
        e.code = static_cast<std::uint16_t>(c.get(2));
        e.device.value = static_cast<std::uint32_t>(c.get(4));
        e.aux = static_cast<std::uint32_t>(c.get(4));
        for (float& f : e.v) {
            f = std::bit_cast<float>(static_cast<std::uint32_t>(c.get(4)));
        }
    }
    if (!c.ok) {
        return Status{StatusCode::ParseError, "truncated replay"};
    }
    *this = std::move(r);
    return Status::ok();
}

void InputRecorder::start(std::size_t reserveTicks, std::size_t reserveEvents, bool allowGrowth) {
    CYPYLOR_SCOPE("CyPylor::InputRecorder::start");
    data_.clear();
    data_.ticks.reserve(reserveTicks);
    data_.events.reserve(reserveEvents);
    pendingFirst_ = 0;
    overflowed_ = false;
    allowGrowth_ = allowGrowth;
    recording_ = true;
}

InputRecording InputRecorder::takeRecording() noexcept {
    recording_ = false;
    InputRecording out = std::move(data_);
    data_ = InputRecording{};
    pendingFirst_ = 0;
    return out;
}

void InputRecorder::onEvent(const RawInputEvent& event) noexcept {
    if (!recording_) {
        return;
    }
    if (data_.events.size() == data_.events.capacity() && !allowGrowth_) {
        overflowed_ = true;
        recording_ = false; // a truncated recording would not replay deterministically
        CYPYLOR_LOG(Warning, "CyPylor::Recorder", "Recording stopped: event capacity exceeded");
        return;
    }
    data_.events.push_back(event);
}

void InputRecorder::onTickEnd(std::uint64_t tickIndex, float dt, std::uint64_t stateHash) noexcept {
    if (!recording_) {
        return;
    }
    if (data_.ticks.size() == data_.ticks.capacity() && !allowGrowth_) {
        overflowed_ = true;
        recording_ = false;
        CYPYLOR_LOG(Warning, "CyPylor::Recorder", "Recording stopped: tick capacity exceeded");
        return;
    }
    InputRecording::Tick t;
    t.tickIndex = tickIndex;
    t.dt = dt;
    t.firstEvent = pendingFirst_;
    t.eventCount = static_cast<std::uint32_t>(data_.events.size()) - pendingFirst_;
    t.stateHash = stateHash;
    data_.ticks.push_back(t);
    pendingFirst_ = static_cast<std::uint32_t>(data_.events.size());
}

} // namespace cypylor
