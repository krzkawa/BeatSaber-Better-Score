#pragma once
// Thin wrapper over the RapidJSON copy that ships with beatsaber-hook.
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace cscore {

struct JsonValue {
    enum class Type { Null, Bool, Number, String, Array, Object } type = Type::Null;
    bool boolean = false;
    double number = 0;
    std::string string;
    std::vector<std::pair<std::string, JsonValue>> members;

    bool isBool() const { return type == Type::Bool; }
    bool isNumber() const { return type == Type::Number; }
    bool isString() const { return type == Type::String; }
    bool isObject() const { return type == Type::Object; }
    JsonValue const* find(std::string_view key) const {
        for (auto const& [name, value] : members)
            if (name == key)
                return &value;
        return nullptr;
    }
};

std::optional<JsonValue> parseJson(std::string const& text, std::string& error);

class JsonWriter {
   public:
    JsonWriter();
    ~JsonWriter();
    JsonWriter& beginObject();
    JsonWriter& endObject();
    JsonWriter& key(std::string const& name);
    JsonWriter& boolean(bool value);
    JsonWriter& number(double value);
    JsonWriter& number(int value);
    JsonWriter& string(std::string const& value);
    std::string str() const;

   private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

}  // namespace cscore
