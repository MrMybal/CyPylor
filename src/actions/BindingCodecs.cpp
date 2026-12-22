// CyPylor - Enhanced Input engine for Cyngine
// Copyright (c) 2026 MrMybal CyberAlien - MIT License
#include "core/Insight.h"
#include "cypylor/actions/Rebinding.h"
#include "cypylor/core/Hash.h"
#include "cypylor/core/Version.h"

#include <charconv>
#include <cstdio>
#include <cstring>
#include <string>

namespace cypylor {

namespace {

// --- little-endian helpers --------------------------------------------------------------------
void putU8(std::vector<std::uint8_t>& out, std::uint8_t v) { out.push_back(v); }
void putU16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFu));
    out.push_back(static_cast<std::uint8_t>(v >> 8));
}
void putU32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFFu));
    }
}
void putU64(std::vector<std::uint8_t>& out, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        out.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFFu));
    }
}

struct Reader {
    std::span<const std::uint8_t> data;
    std::size_t pos = 0;
    bool ok = true;

    bool need(std::size_t n) noexcept {
        if (!ok || pos + n > data.size()) {
            ok = false;
            return false;
        }
        return true;
    }
    std::uint8_t u8() noexcept { return need(1) ? data[pos++] : 0; }
    std::uint16_t u16() noexcept {
        if (!need(2)) {
            return 0;
        }
        const auto v = static_cast<std::uint16_t>(data[pos] | (data[pos + 1] << 8));
        pos += 2;
        return v;
    }
    std::uint32_t u32() noexcept {
        if (!need(4)) {
            return 0;
        }
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            v |= static_cast<std::uint32_t>(data[pos + i]) << (8 * i);
        }
        pos += 4;
        return v;
    }
    std::uint64_t u64() noexcept {
        if (!need(8)) {
            return 0;
        }
        std::uint64_t v = 0;
        for (int i = 0; i < 8; ++i) {
            v |= static_cast<std::uint64_t>(data[pos + i]) << (8 * i);
        }
        pos += 8;
        return v;
    }
};

constexpr char kBinaryMagic[4] = {'C', 'Y', 'P', 'B'};
constexpr const char* kTextHeader = "cypylor-bindings";

bool parseHex64(std::string_view text, std::uint64_t& out) noexcept {
    if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        text.remove_prefix(2);
    }
    if (text.empty()) {
        return false;
    }
    const auto res = std::from_chars(text.data(), text.data() + text.size(), out, 16);
    return res.ec == std::errc{} && res.ptr == text.data() + text.size();
}

std::string_view trim(std::string_view s) noexcept {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) {
        s.remove_suffix(1);
    }
    return s;
}

std::string_view token(std::string_view& rest) noexcept {
    rest = trim(rest);
    const auto pos = rest.find_first_of(" \t");
    std::string_view tok = rest.substr(0, pos);
    rest = pos == std::string_view::npos ? std::string_view{} : rest.substr(pos);
    return tok;
}

} // namespace

// ---------------------------------------------------------------------------
// Text codec
// ---------------------------------------------------------------------------
Status TextBindingCodec::encode(const BindingProfile& profile, std::vector<std::uint8_t>& out) const {
    CYPYLOR_SCOPE("CyPylor::TextBindingCodec::encode");
    std::string text;
    char line[256];
    std::snprintf(line, sizeof(line), "%s %u\nprofile %s\n", kTextHeader,
                  static_cast<unsigned>(kBindingFormatVersion), profile.name());
    text += line;
    for (const BindingOverride& o : profile.overrides()) {
        char source[96];
        if (formatInputSource(o.source, source) == 0) {
            return Status{StatusCode::InvalidArgument, "source cannot be formatted"};
        }
        std::snprintf(line, sizeof(line), "bind 0x%016llx 0x%016llx %u %s\n",
                      static_cast<unsigned long long>(o.context.value),
                      static_cast<unsigned long long>(o.action.value), static_cast<unsigned>(o.slot), source);
        text += line;
    }
    out.assign(text.begin(), text.end());
    return Status::ok();
}

Status TextBindingCodec::decode(std::span<const std::uint8_t> data, BindingProfile& out) const {
    CYPYLOR_SCOPE("CyPylor::TextBindingCodec::decode");
    std::string_view text(reinterpret_cast<const char*>(data.data()), data.size());
    BindingProfile result;
    bool headerSeen = false;
    std::size_t ignored = 0; // a line that cannot be read costs that line, not the others
    while (!text.empty()) {
        const auto nl = text.find('\n');
        std::string_view line = trim(text.substr(0, nl));
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        if (line.empty() || line.front() == '#') {
            continue;
        }
        std::string_view rest = line;
        const std::string_view keyword = token(rest);
        if (!headerSeen) {
            if (keyword != kTextHeader) {
                return Status{StatusCode::ParseError, "missing cypylor-bindings header"};
            }
            unsigned version = 0;
            const std::string_view v = token(rest);
            const auto res = std::from_chars(v.data(), v.data() + v.size(), version);
            if (res.ec != std::errc{} || version != kBindingFormatVersion) {
                return Status{StatusCode::VersionMismatch, "unsupported bindings version"};
            }
            headerSeen = true;
        } else if (keyword == "profile") {
            result.setName(trim(rest));
        } else if (keyword == "bind") {
            std::uint64_t ctx = 0;
            std::uint64_t act = 0;
            unsigned slot = 0;
            if (!parseHex64(token(rest), ctx) || !parseHex64(token(rest), act)) {
                ++ignored;
                continue;
            }
            const std::string_view slotText = token(rest);
            const auto res = std::from_chars(slotText.data(), slotText.data() + slotText.size(), slot);
            InputSource source;
            if (res.ec != std::errc{} || slot > 255 || !parseInputSource(trim(rest), source)) {
                ++ignored;
                continue;
            }
            result.set(BindingOverride{ContextId{ctx}, ActionId{act}, static_cast<std::uint8_t>(slot), source});
        } else {
            ++ignored;
        }
    }
    if (!headerSeen) {
        return Status{StatusCode::ParseError, "empty bindings document"};
    }
    if (ignored > 0 && result.size() == 0) {
        return Status{StatusCode::ParseError, "no readable binding"};
    }
    out = std::move(result);
    if (ignored > 0) {
        CYPYLOR_LOG(Warning, "CyPylor::Bindings", "Unreadable lines ignored in a bindings file");
        return Status{StatusCode::Ok, "unreadable lines ignored"};
    }
    return Status::ok();
}

// ---------------------------------------------------------------------------
// Binary codec
// ---------------------------------------------------------------------------
Status BinaryBindingCodec::encode(const BindingProfile& profile, std::vector<std::uint8_t>& out) const {
    CYPYLOR_SCOPE("CyPylor::BinaryBindingCodec::encode");
    out.clear();
    for (char c : kBinaryMagic) {
        out.push_back(static_cast<std::uint8_t>(c));
    }
    putU16(out, kBindingFormatVersion);
    const std::size_t nameLen = std::strlen(profile.name());
    putU16(out, static_cast<std::uint16_t>(nameLen));
    out.insert(out.end(), profile.name(), profile.name() + nameLen);
    putU32(out, static_cast<std::uint32_t>(profile.size()));
    for (const BindingOverride& o : profile.overrides()) {
        putU64(out, o.context.value);
        putU64(out, o.action.value);
        putU8(out, o.slot);
        putU8(out, static_cast<std::uint8_t>(o.source.kind));
        putU8(out, o.source.component);
        putU16(out, o.source.code);
    }
    putU32(out, crc32(out.data(), out.size()));
    return Status::ok();
}

Status BinaryBindingCodec::decode(std::span<const std::uint8_t> data, BindingProfile& out) const {
    CYPYLOR_SCOPE("CyPylor::BinaryBindingCodec::decode");
    if (data.size() < 4 + 2 + 2 + 4 + 4 || std::memcmp(data.data(), kBinaryMagic, 4) != 0) {
        return Status{StatusCode::ParseError, "not a CYPB bindings blob"};
    }
    const std::size_t body = data.size() - 4;
    Reader tail{data, body};
    if (tail.u32() != crc32(data.data(), body)) {
        return Status{StatusCode::ChecksumMismatch, "bindings blob corrupted"};
    }
    Reader r{data.first(body), 4};
    if (r.u16() != kBindingFormatVersion) {
        return Status{StatusCode::VersionMismatch, "unsupported bindings version"};
    }
    const std::uint16_t nameLen = r.u16();
    if (!r.need(nameLen)) {
        return Status{StatusCode::ParseError, "truncated name"};
    }
    BindingProfile result(std::string_view(reinterpret_cast<const char*>(data.data() + r.pos), nameLen));
    r.pos += nameLen;
    const std::uint32_t count = r.u32();
    for (std::uint32_t i = 0; i < count && r.ok; ++i) {
        BindingOverride o;
        o.context.value = r.u64();
        o.action.value = r.u64();
        o.slot = r.u8();
        const std::uint8_t kind = r.u8();
        o.source.component = r.u8();
        o.source.code = r.u16();
        if (kind >= static_cast<std::uint8_t>(SourceKind::Count)) {
            return Status{StatusCode::ParseError, "invalid source kind"};
        }
        o.source.kind = static_cast<SourceKind>(kind);
        if (r.ok) {
            result.set(o);
        }
    }
    if (!r.ok || r.pos != body) {
        return Status{StatusCode::ParseError, "truncated bindings blob"};
    }
    out = std::move(result);
    return Status::ok();
}

} // namespace cypylor
