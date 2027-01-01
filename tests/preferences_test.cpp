// g++ -std=c++20 -Wall -Wextra -Werror -I. tests/preferences_test.cpp
#include "core/Preferences.h"

#include <cassert>
#include <map>

using namespace daw;

int main()
{
    std::map<std::string, std::string> store;
    const auto read = [&](const char* key) -> std::optional<std::string> {
        const auto found = store.find(key);
        return found == store.end() ? std::nullopt : std::optional{found->second};
    };

    assert(loadPreferences(read).recordBits == 24);
    assert(loadPreferences(read).autosaveMinutes == 10);

    Preferences changed;
    changed.interfaceScale = 130;
    changed.armExclusive = false;
    changed.projectsFolder = "D:\\Música";
    savePreferences(changed, [&](const char* key, const std::string& value) { store[key] = value; });
    const auto back = loadPreferences(read);
    assert(back.interfaceScale == 130 && !back.armExclusive && back.projectsFolder == changed.projectsFolder);

    store = {{"escala", "999"}, {"grade", "abc"}, {"formatoBits", "20"}, {"armarUma", "sim"}, {"copiaMinutos", ""}};
    const auto bad = loadPreferences(read);
    assert(bad.interfaceScale == 150 && bad.gridStrength == 100 && bad.recordBits == 24);
    assert(bad.armExclusive && bad.autosaveMinutes == 10);

    assert(stepped(gridStrengthRange, 100, 1) == 100);
    assert(stepped(interfaceScaleRange, 100, -1) == 90);

    Preferences inputs;
    setInputName(inputs, "Entrada 1", "Voz");
    setInputName(inputs, "Entrada 12", "Sala");
    setInputName(inputs, "Entrada 1", "Violão");
    assert(inputName(inputs, "Entrada 1") == "Violão" && inputName(inputs, "Entrada 12") == "Sala");
    setInputName(inputs, "Entrada 1", "");
    assert(inputName(inputs, "Entrada 1").empty() && inputName(inputs, "Entrada 12") == "Sala");
    setInputHidden(inputs, "Entrada 2", true);
    assert(inputHidden(inputs, "Entrada 2") && !inputHidden(inputs, "Entrada 1"));
    setInputHidden(inputs, "Entrada 2", false);
    assert(!inputHidden(inputs, "Entrada 2"));

    assert(!autosaveDue(0, 9999, true, false));
    assert(!autosaveDue(5, 299, true, false));
    assert(!autosaveDue(5, 300, false, false));
    assert(!autosaveDue(5, 300, true, true));
    assert(autosaveDue(5, 300, true, false));

    const auto name = autosaveName("Estrada", "2027-01-01 10-00-00", ".prc");
    assert(name != "Estrada.prc");
    std::vector<std::string> names{"Estrada.prc", "Outro (cópia 2020).prc"};
    for (int i = 10; i < 22; ++i) {
        names.push_back(autosaveName("Estrada", "2027-01-01 10-" + std::to_string(i) + "-00", ".prc"));
    }
    const auto old = autosavePrune(names, "Estrada");
    assert(old.size() == 2 && old.front().find("10-10-00") != std::string::npos);
}
