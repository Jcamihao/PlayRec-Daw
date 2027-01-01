#include "ui/theme/Resources.h"

#include <BinaryData.h>

#include <juce_core/juce_core.h>

namespace daw::ui {
std::pair<const char*, int> resource(const char* fileName)
{
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i) {
        if (juce::String{BinaryData::originalFilenames[i]}.endsWith(fileName)) {
            int size = 0;
            const auto* data = BinaryData::getNamedResource(BinaryData::namedResourceList[i], size);
            return {data, size};
        }
    }
    return {nullptr, 0};
}
}  // namespace daw::ui
