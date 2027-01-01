#pragma once

#include <algorithm>
#include <string>
#include <vector>

namespace daw {
// Nome da faixa colada ou duplicada: "Guitarra" vira "Guitarra 2"; "Guitarra 2" vira o próximo livre.
inline std::string copyName(const std::string& name, const std::vector<std::string>& taken)
{
    auto base = name;
    const auto digits = base.find_last_not_of("0123456789");
    if (digits != std::string::npos && digits + 1 < base.size() && base[digits] == ' ') {
        base.erase(digits);
    }
    for (int number = 2;; ++number) {
        const auto candidate = base + " " + std::to_string(number);
        if (std::find(taken.begin(), taken.end(), candidate) == taken.end()) {
            return candidate;
        }
    }
}
}  // namespace daw
