#include <catch2/catch_test_macros.hpp>

#include "tysiac/version.hpp"

TEST_CASE("the version string is 0.1.0") { CHECK(tysiac::version() == "0.1.0"); }
