#include "json.hpp"

#include <cmath>

#include "beatsaber-hook/shared/rapidjson/include/rapidjson/document.h"
#include "beatsaber-hook/shared/rapidjson/include/rapidjson/error/en.h"
#include "beatsaber-hook/shared/rapidjson/include/rapidjson/prettywriter.h"
#include "beatsaber-hook/shared/rapidjson/include/rapidjson/stringbuffer.h"

namespace cscore {

namespace {
// Our files are two levels deep. Array contents are never needed, so they are not converted.
JsonValue convert(rapidjson::Value const& in, int depth) {
    JsonValue out;
    if (in.IsBool()) {
        out.type = JsonValue::Type::Bool;
        out.boolean = in.GetBool();
    } else if (in.IsNumber()) {
        out.type = JsonValue::Type::Number;
        out.number = in.GetDouble();
    } else if (in.IsString()) {
        out.type = JsonValue::Type::String;
        out.string.assign(in.GetString(), in.GetStringLength());
    } else if (in.IsArray()) {
        out.type = JsonValue::Type::Array;
    } else if (in.IsObject()) {
        out.type = JsonValue::Type::Object;
        if (depth < 4)
            for (auto const& member : in.GetObject())
                out.members.emplace_back(std::string(member.name.GetString(), member.name.GetStringLength()), convert(member.value, depth + 1));
    }
    return out;
}
}  // namespace

std::optional<JsonValue> parseJson(std::string const& text, std::string& error) {
    rapidjson::Document document;
    // iterative parsing cannot overflow the stack on deeply nested input
    document.Parse<rapidjson::kParseIterativeFlag | rapidjson::kParseFullPrecisionFlag | rapidjson::kParseValidateEncodingFlag>(text.data(), text.size());
    if (document.HasParseError()) {
        error = std::string("Damaged file: ") + rapidjson::GetParseError_En(document.GetParseError());
        return std::nullopt;
    }
    return convert(document, 0);
}

struct JsonWriter::Impl {
    rapidjson::StringBuffer buffer;
    rapidjson::PrettyWriter<rapidjson::StringBuffer> writer{buffer};
};
JsonWriter::JsonWriter() : impl(std::make_unique<Impl>()) {}
JsonWriter::~JsonWriter() = default;
JsonWriter& JsonWriter::beginObject() {
    impl->writer.StartObject();
    return *this;
}
JsonWriter& JsonWriter::endObject() {
    impl->writer.EndObject();
    return *this;
}
JsonWriter& JsonWriter::key(std::string const& name) {
    impl->writer.Key(name.data(), static_cast<rapidjson::SizeType>(name.size()));
    return *this;
}
JsonWriter& JsonWriter::boolean(bool value) {
    impl->writer.Bool(value);
    return *this;
}
JsonWriter& JsonWriter::number(double value) {
    impl->writer.Double(std::isfinite(value) ? value : 0);
    return *this;
}
JsonWriter& JsonWriter::number(int value) {
    impl->writer.Int(value);
    return *this;
}
JsonWriter& JsonWriter::string(std::string const& value) {
    impl->writer.String(value.data(), static_cast<rapidjson::SizeType>(value.size()));
    return *this;
}
std::string JsonWriter::str() const {
    return impl->buffer.GetString();
}

}  // namespace cscore
