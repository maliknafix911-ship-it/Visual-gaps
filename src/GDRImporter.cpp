#include "GDRImporter.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace {
struct Value {
    enum class Type { Nil, Boolean, Number, String, Array, Map } type = Type::Nil;
    bool boolean = false;
    double number = 0.0;
    std::string string;
    std::vector<Value> array;
    std::vector<std::pair<std::string, Value>> map;

    Value const* get(char const* key) const {
        if (type != Type::Map) return nullptr;
        for (auto const& item : map)
            if (item.first == key) return &item.second;
        return nullptr;
    }
    bool asNumber(double& out) const {
        if (type != Type::Number || !std::isfinite(number)) return false;
        out = number;
        return true;
    }
    bool asBool(bool& out) const {
        if (type != Type::Boolean) return false;
        out = boolean;
        return true;
    }
    bool asString(std::string& out) const {
        if (type != Type::String) return false;
        out = string;
        return true;
    }
};

class Decoder {
public:
    explicit Decoder(std::istream& in) : m_in(in) {}

    bool read(Value& out, unsigned depth = 0) {
        if (depth > 32) return false;
        int first = m_in.get();
        if (first == EOF) return false;
        uint8_t tag = static_cast<uint8_t>(first);

        if (tag <= 0x7f) return setNumber(out, tag);
        if (tag >= 0xe0) return setNumber(out, static_cast<int8_t>(tag));
        if ((tag & 0xe0) == 0xa0) return readString(out, tag & 0x1f);
        if ((tag & 0xf0) == 0x90) return readArray(out, tag & 0x0f, depth);
        if ((tag & 0xf0) == 0x80) return readMap(out, tag & 0x0f, depth);

        switch (tag) {
            case 0xc0: out = Value{}; return true;
            case 0xc2: case 0xc3:
                out.type = Value::Type::Boolean; out.boolean = tag == 0xc3; return true;
            case 0xca: {
                uint32_t bits; if (!readBE(bits)) return false;
                float f; std::memcpy(&f, &bits, sizeof(f)); return setNumber(out, f);
            }
            case 0xcb: {
                uint64_t bits; if (!readBE(bits)) return false;
                double d; std::memcpy(&d, &bits, sizeof(d)); return setNumber(out, d);
            }
            case 0xcc: { uint8_t v; if (!readBE(v)) return false; return setNumber(out, v); }
            case 0xcd: { uint16_t v; if (!readBE(v)) return false; return setNumber(out, v); }
            case 0xce: { uint32_t v; if (!readBE(v)) return false; return setNumber(out, v); }
            case 0xcf: { uint64_t v; if (!readBE(v)) return false; return setNumber(out, static_cast<double>(v)); }
            case 0xd0: { int8_t v; if (!readBE(v)) return false; return setNumber(out, v); }
            case 0xd1: { int16_t v; if (!readBE(v)) return false; return setNumber(out, v); }
            case 0xd2: { int32_t v; if (!readBE(v)) return false; return setNumber(out, v); }
            case 0xd3: { int64_t v; if (!readBE(v)) return false; return setNumber(out, static_cast<double>(v)); }
            case 0xd9: { uint8_t n; return readBE(n) && readString(out, n); }
            case 0xda: { uint16_t n; return readBE(n) && readString(out, n); }
            case 0xdb: { uint32_t n; return readBE(n) && readString(out, n); }
            case 0xdc: { uint16_t n; return readArray(out, n, depth); }
            case 0xdd: { uint32_t n; return readArray(out, n, depth); }
            case 0xde: { uint16_t n; return readMap(out, n, depth); }
            case 0xdf: { uint32_t n; return readMap(out, n, depth); }
            case 0xc4: return skipLength<uint8_t>();
            case 0xc5: return skipLength<uint16_t>();
            case 0xc6: return skipLength<uint32_t>();
            default: return false;
        }
    }

private:
    template<class T> bool readBE(T& value) {
        uint8_t bytes[sizeof(T)];
        if (!m_in.read(reinterpret_cast<char*>(bytes), sizeof(T))) return false;
        uint64_t bits = 0;
        for (uint8_t b : bytes) bits = (bits << 8) | b;
        value = static_cast<T>(bits);
        return true;
    }
    template<class T> bool skipLength() {
        T n; if (!readBE(n) || n > 16 * 1024 * 1024) return false;
        m_in.ignore(static_cast<std::streamsize>(n));
        return static_cast<bool>(m_in);
    }
    bool setNumber(Value& out, double n) {
        if (!std::isfinite(n)) return false;
        out = Value{}; out.type = Value::Type::Number; out.number = n; return true;
    }
    bool readString(Value& out, uint32_t n) {
        if (n > 16 * 1024 * 1024) return false;
        out = Value{}; out.type = Value::Type::String;
        out.string.resize(n);
        return n == 0 || static_cast<bool>(m_in.read(out.string.data(), n));
    }
    bool readArray(Value& out, uint32_t n, unsigned depth) {
        if (n > 1000000) return false;
        out = Value{}; out.type = Value::Type::Array; out.array.resize(n);
        for (auto& v : out.array) if (!read(v, depth + 1)) return false;
        return true;
    }
    bool readMap(Value& out, uint32_t n, unsigned depth) {
        if (n > 100000) return false;
        out = Value{}; out.type = Value::Type::Map; out.map.reserve(n);
        for (uint32_t i = 0; i < n; ++i) {
            Value key, value;
            if (!read(key, depth + 1) || key.type != Value::Type::String ||
                !read(value, depth + 1)) return false;
            out.map.emplace_back(std::move(key.string), std::move(value));
        }
        return true;
    }
    std::istream& m_in;
};

bool numberField(Value const& obj, char const* key, double& out) {
    auto* value = obj.get(key);
    return value && value->asNumber(out);
}
}

bool importXdBotGDR(std::istream& stream, MacroData& output) {
    Decoder decoder(stream);
    Value root;
    if (!decoder.read(root) || root.type != Value::Type::Map) return false;

    auto* level = root.get("level");
    auto* inputs = root.get("inputs");
    double levelID = 0.0, framerate = 0.0;
    if (!level || !inputs || inputs->type != Value::Type::Array ||
        !numberField(*level, "id", levelID) ||
        !numberField(root, "framerate", framerate) ||
        framerate < 1.0 || framerate > 1000.0 ||
        levelID < 0.0 || levelID > std::numeric_limits<int>::max())
        return false;

    std::string levelName;
    auto* name = level->get("name");
    if (!name || !name->asString(levelName)) return false;

    MacroData parsed;
    parsed.version = 2;
    parsed.levelID = static_cast<int>(levelID);
    parsed.levelName = std::move(levelName);

    uint64_t previousFrame = 0;
    for (auto const& event : inputs->array) {
        double frameValue = 0.0, buttonValue = 0.0;
        bool down = false, player2 = false;
        if (!numberField(event, "frame", frameValue) ||
            !numberField(event, "btn", buttonValue) ||
            !event.get("down") || !event.get("down")->asBool(down))
            return false;
        if (auto* p2 = event.get("2p"); p2 && !p2->asBool(player2))
            return false;
        if (player2) continue;
        if (frameValue < 0.0 || frameValue > 100000000.0 ||
            std::floor(frameValue) != frameValue ||
            buttonValue < 0.0 || buttonValue > 32.0 ||
            std::floor(buttonValue) != buttonValue)
            return false;

        uint64_t frame = static_cast<uint64_t>(frameValue);
        if (!parsed.inputs.empty() && frame < previousFrame) return false;
        previousFrame = frame;

        // Visual Gaps uses half-tick units: one full game frame is two units.
        // Keep the source frame rate in mind; xdBot .gdr frames are frame-indexed.
        if (frame > std::numeric_limits<uint64_t>::max() / 2) return false;
        parsed.inputs.push_back({
            frame * 2,
            static_cast<int>(buttonValue),
            down
        });
    }

    if (parsed.inputs.empty()) return false;
    output = std::move(parsed);
    return true;
}
