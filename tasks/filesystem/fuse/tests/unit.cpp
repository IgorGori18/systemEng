#include "mycpu/device.hpp"

#include <array>
#include <cstdint>
#include <cstring>

#if __has_include(<catch2/catch_all.hpp>)
#include <catch2/catch_all.hpp>
#else
#include <catch2/catch.hpp>
#endif

TEST_CASE("device queue", "[fuse][unit]") {
  mycpu::Device d(3);

  d.Enqueue(2);
  d.Enqueue(1);

  REQUIRE(d.DrainCtrl() == "2\n1\n");
  REQUIRE(d.DrainCtrl().empty());
}

TEST_CASE("vector add instruction", "[fuse][unit]") {
  mycpu::Device d(1);

  auto& lram = d.Lram(0);
  lram.resize(400, 0);

  for (std::size_t i = 0; i < 100; ++i) {
    lram[i] = static_cast<uint8_t>(i);
    lram[100 + i] = static_cast<uint8_t>(2 * i);
  }

  d.Pram(0) = "[u16:200:400]add(u8:0:100,u8:100:200)\n";
  d.Enqueue(0);

  REQUIRE(d.DrainCtrl() == "0\n");

  for (std::size_t i = 0; i < 100; ++i) {
    uint16_t value = 0;
    std::memcpy(&value, lram.data() + 200 + i * sizeof(uint16_t), sizeof(uint16_t));
    REQUIRE(value == static_cast<uint16_t>(3 * i));
  }
}

TEST_CASE("multiple instructions", "[fuse][unit]") {
  mycpu::Device d(1);
  auto& lram = d.Lram(0);
  lram.resize(32, 0);
  lram[0] = 20;
  lram[1] = 5;

  d.Pram(0) = "[u8:10:11]sub(u8:0:1,u8:1:2)\n[u8:11:12]mul(u8:10:11,u8:1:2)\n";
  d.Enqueue(0);
  REQUIRE(d.DrainCtrl() == "0\n");

  REQUIRE(lram[10] == 15);
  REQUIRE(lram[11] == 75);
}

