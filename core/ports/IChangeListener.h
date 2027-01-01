#pragma once


namespace daw {
class IChangeListener {
public:
    virtual ~IChangeListener() = default;
    virtual void projectChanged() = 0;
};
}  // namespace daw
