#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mycpu {

class Device {
 public:
  struct Unit {
    std::vector<uint8_t> lram;
    std::string pram;
  };

  explicit Device(std::size_t units);

  std::size_t UnitCount() const;

  std::vector<uint8_t>& Lram(std::size_t unit);
  const std::vector<uint8_t>& Lram(std::size_t unit) const;

  std::string& Pram(std::size_t unit);
  const std::string& Pram(std::size_t unit) const;

  void Enqueue(std::size_t unit);

  std::optional<std::size_t> ProcessOne();

  std::string DrainCtrl();

 private:
  struct Argument {
    enum class Type {
      kI8,
      kU8,
      kI16,
      kU16,
      kI32,
      kU32,
      kF32,
    };

    Type type;
    std::size_t begin;
    std::size_t end;
  };

  enum class Operation {
    kAdd,
    kSub,
    kMul,
    kDiv,
    kMod,
  };

  struct Instruction {
    Argument out;
    Operation op;
    std::vector<Argument> in;
  };

  static Instruction ParseInstruction(std::string_view line);
  static Argument ParseArgument(std::string_view token);
  static Operation ParseOperation(std::string_view token);

  static std::size_t TypeSize(Argument::Type type);
  static bool IsFloat(Argument::Type type);

  static double ReadValue(const std::vector<uint8_t>& lram, const Argument& arg,
                          std::size_t index);
  static void WriteValue(std::vector<uint8_t>& lram, const Argument& arg,
                         std::size_t index, double value);

  static double Apply(Operation op, double lhs, double rhs, bool integral);

  void Execute(std::size_t unit);

 private:
  std::vector<Unit> units_;
  std::deque<std::size_t> ctrl_queue_;
};

}  // namespace mycpu

