#pragma once
// Text model behind the in-game formula keypad: a cursor that moves over whole words,
// so names like swingAccuracy are entered and deleted with one press.

#include <string>
#include <string_view>

namespace cscore {

class FormulaEdit {
   public:
    void set(std::string text);
    std::string const& text() const { return text_; }
    size_t cursor() const { return cursor_; }

    /// Inserts at the cursor. Adds spaces around operators and between names. Returns false when the text would get too long.
    bool insert(std::string_view token);
    void backspace();
    void left();
    void right();
    void home() { cursor_ = 0; }
    void end() { cursor_ = text_.size(); }
    /// The text with a cursor mark in it.
    std::string display(std::string_view mark = "|") const;

   private:
    size_t tokenStart(size_t from) const;
    size_t tokenEnd(size_t from) const;
    std::string text_;
    size_t cursor_ = 0;
};

}  // namespace cscore
