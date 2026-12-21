/**
 * @file NativeFunctions.cpp
 * @brief Implementation of the native functions. See NativeFunctions.hpp.
 */
#include "runtime/NativeFunctions.hpp"
#include <chrono>

Value ClockFunction::call(Interpreter &, std::vector<Value>)
{
    using namespace std::chrono;
    auto sinceEpoch = system_clock::now().time_since_epoch();
    return duration_cast<duration<double>>(sinceEpoch).count();
}

void defineNativeFunctions(Environment &globals) {
    globals.define("clock", std::make_shared<ClockFunction>());
}
