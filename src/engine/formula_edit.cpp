#include "formula_edit.hpp"

#include <cctype>

#include "formula.hpp"

namespace cscore {

static bool isWord(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.';
}
static bool isNameStart(char c) {
    return std::isalpha(static_cast<unsigned char>(c));
}
static bool isPair(char a, char b) {
    return (b == '=' && (a == '<' || a == '>' || a == '=' || a == '!')) || (a == b && (a == '&' || a == '|'));
}
static bool isSpacedOperator(std::string_view s) {
    return !s.empty() && s.find_first_not_of("+-*/%^<>=!&|") == s.npos && s != "!";
}

void FormulaEdit::set(std::string text) {
    text_ = std::move(text);
    cursor_ = text_.size();
}

size_t FormulaEdit::tokenStart(size_t at) const {
    while (at > 0 && text_[at - 1] == ' ')
        at--;
    if (at == 0)
        return 0;
    if (!isWord(text_[at - 1])) {
        at--;
        return at > 0 && isPair(text_[at - 1], text_[at]) ? at - 1 : at;
    }
    size_t start = at;
    while (start > 0 && isWord(text_[start - 1]))
        start--;
    // names go as a whole, numbers digit by digit
    return isNameStart(text_[start]) ? start : at - 1;
}

size_t FormulaEdit::tokenEnd(size_t at) const {
    while (at < text_.size() && text_[at] == ' ')
        at++;
    if (at >= text_.size())
        return text_.size();
    if (!isWord(text_[at]))
        return at + (at + 1 < text_.size() && isPair(text_[at], text_[at + 1]) ? 2 : 1);
    if (!isNameStart(text_[at]))
        return at + 1;
    while (at < text_.size() && isWord(text_[at]))
        at++;
    return at;
}

bool FormulaEdit::insert(std::string_view token) {
    if (token.empty())
        return true;
    std::string piece(token);
    bool spaced = isSpacedOperator(token);
    char before = cursor_ > 0 ? text_[cursor_ - 1] : '\0';
    char after = cursor_ < text_.size() ? text_[cursor_] : '\0';
    if (before != '\0' && before != ' ' && ((spaced && before != '(') || (isWord(before) && isNameStart(token[0]))))
        piece.insert(0, " ");
    if (token == "," || (spaced && before != '\0' && before != '('))
        piece += ' ';
    else if (isWord(piece.back()) && isNameStart(piece.back()) && isWord(after))
        piece += ' ';
    if (text_.size() + piece.size() > Formula::kMaxLength)
        return false;
    text_.insert(cursor_, piece);
    cursor_ += piece.size();
    return true;
}

void FormulaEdit::backspace() {
    size_t start = tokenStart(cursor_);
    text_.erase(start, cursor_ - start);
    cursor_ = start;
}

void FormulaEdit::left() {
    cursor_ = tokenStart(cursor_);
}

void FormulaEdit::right() {
    cursor_ = tokenEnd(cursor_);
}

std::string FormulaEdit::display(std::string_view mark) const {
    std::string out = text_;
    out.insert(cursor_, mark);
    return out;
}

}  // namespace cscore
