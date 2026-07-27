#pragma once

namespace cpa {

class Logger final {
public:
    static void Write(const char* message, bool appendToFile);
};

}  // namespace cpa
