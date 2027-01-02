#pragma once

#include <optional>
#include <string>

#ifdef TESTCOE_ENABLE_TEST_HOOKS
    #include <testcoe/utils/env.hpp>
    #include <cstdlib>
#endif

namespace testcoe
{
    namespace internal
    {
        // Lets the integration tests force paths that can't happen on demand. Set TESTCOE_TEST_HOOK to "name" or
        // "name=value". Only compiled in when the testcoe tests are built, shipped builds have no env read.
#ifdef TESTCOE_ENABLE_TEST_HOOKS
        inline std::optional<long long> hook_value(const std::string &name)
        {
            std::string spec = get_env("TESTCOE_TEST_HOOK").value_or("");
            // the trailing '=' keeps a bare name matching and stops "dladdr" matching "dladdr_fail"
            spec += '=';
            const std::string key = name + '=';
            if (spec.compare(0, key.size(), key) != 0) return std::nullopt;
            return std::strtoll(spec.c_str() + key.size(), nullptr, 10);
        }
#else
        inline std::optional<long long> hook_value(const std::string &)
        {
            return std::nullopt;
        }
#endif
    } // namespace internal
} // namespace testcoe
