// Prints the reference tables from the same data the mod uses. Run through scripts/docs.sh.
#include <cstdio>
#include <cstring>
#include "../src/engine/config.hpp"
#include "../src/engine/formula.hpp"
using namespace cscore;
static std::string cell(std::string s) { for (size_t i = 0; (i = s.find('|', i)) != s.npos; i += 2) s.insert(i, "\\"); return s; }
int main(int argc, char** argv) {
    if (argc > 1 && !std::strcmp(argv[1], "formulas")) {
        std::puts("## Variables\n\nThe last four columns show which formulas may use the variable.\n\n| Variable | Meaning | Note | Swing | Cut | Multiplier |\n|---|---|:-:|:-:|:-:|:-:|");
        for (auto const& v : variables()) { std::printf("| `%s` | %s |", v.name, cell(v.description).c_str()); for (auto s : {FormulaStage::Note, FormulaStage::Swing, FormulaStage::Cut, FormulaStage::Multiplier}) std::printf(" %s |", v.stages & uint8_t(s) ? "yes" : ""); std::puts(""); }
        std::puts("\n## Functions\n\n| Function | Inputs | Meaning |\n|---|:-:|---|");
        for (auto const& f : functions()) std::printf("| `%s` | %d | %s |\n", f.name, f.args, cell(f.description).c_str());
        return 0;
    }
    std::puts("## Presets\n"); for (auto const& p : presets()) std::printf("- **%s**: %s\n", p.name, p.description);
    Section last = Section::Count; std::string group; Config d;
    for (auto const& f : fields()) {
        if (f.section != last) { std::printf("\n## %s\n", sectionName(f.section)); last = f.section; group.clear(); }
        if (f.group != group) { group = f.group; std::printf("\n### %s\n\n| Setting | Key in files | Range | Default | What it does |\n|---|---|---|---|---|\n", group.c_str()); }
        std::printf("| %s | `%s` | ", f.label.c_str(), f.key.c_str());
        switch (f.type) {
            case FieldType::Bool: std::printf("on / off | %s", f.asBool(d) ? "on" : "off"); break;
            case FieldType::Int: std::printf("%g to %g | %d", f.min, f.max, f.asInt(d)); break;
            case FieldType::Float: std::printf("%.10g to %.10g | %.10g", f.min, f.max, f.asFloat(d)); break;
            case FieldType::Enum: for (size_t i = 0; i < f.options.size(); i++) std::printf("%s%s", i ? ", " : "", f.options[i].c_str()); std::printf(" | %s", f.options[f.asInt(d)].c_str()); break;
            case FieldType::Text: std::printf("formula | `%s`", cell(f.asText(d)).c_str()); break;
        }
        std::printf(" | %s |\n", cell(f.hint).c_str());
    }
}
