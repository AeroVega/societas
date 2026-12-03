#include "doctest/doctest.h"
#include "societas/greeting.h"

TEST_CASE("greeting names the simulation core") {
    CHECK(societas::greeting().find("Societas") != std::string::npos);
}
