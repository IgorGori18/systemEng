#include "mycpu/device.hpp"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstring>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace mycpu {
namespace {

std::string TrimSpaces(std::string_view in) {
  std::string out;
  out.reserve(in.size());
  for (char c : in) {
    if (!std::isspace(static_cast<unsigned char>(c))) {
      out.push_back(c);
    }
  }
  return out;
}

long ParseLong(std::string_view sv) {
  long value = 0;
  const char* first = sv.data();
  const char* last = sv.data() + sv.size();
  auto [ptr, ec] = std::from_chars(first, last, value);
  if (ec != std::errc{} || ptr != last) {
    throw std::runtime_error("invalid integer");
  }
  return value;
}

}  // namespace

Device::Device(std::size_t units) : units_(units) {
}

std::size_t Device::UnitCount() const {
  return units_.size();
}

std::vector<uint8_t>& Device::Lram(std::size_t unit) {
  return units_.at(unit).lram;
}

const std::vector<uint8_t>& Device::Lram(std::size_t unit) const {
  return units_.at(unit).lram;
}

std::string& Device::Pram(std::size_t unit) {
  return units_.at(unit).pram;
}

const std::string& Device::Pram(std::size_t unit) const {
  return units_.at(unit).pram;
}

void Device::Enqueue(std::size_t unit) {
  if (unit >= units_.size()) {
    throw std::out_of_range("unit index");
  }
  ctrl_queue_.push_back(unit);
}

std::optional<std::size_t> Device::ProcessOne() {
  if (ctrl_queue_.empty()) {
    return std::nullopt;
  }
  const std::size_t unit = ctrl_queue_.front();
  ctrl_queue_.pop_front();
  Execute(unit);
  return unit;
}

std::string Device::DrainCtrl() {
  std::string out;
  while (!ctrl_queue_.empty()) {
    auto id = ProcessOne();
    if (!id.has_value()) {
      break;
    }
    out += std::to_string(*id);
    out.push_back('\n');
  }
  return out;
}

Device::Instruction Device::ParseInstruction(std::string_view line) {
  const std::string normalized = TrimSpaces(line);
  std::string_view view(normalized);
  if (view.empty()) {
    throw std::runtime_error("empty line");
  }

  const std::size_t out_open = view.find('[');
  const std::size_t out_close = view.find(']');
  const std::size_t args_open = view.find('(', out_close + 1);
  const std::size_t args_close = view.rfind(')');

  if (out_open != 0 || out_close == std::string_view::npos ||
      args_open == std::string_view::npos || args_close == std::string_view::npos ||
      args_close <= args_open) {
    throw std::runtime_error("invalid instruction");
  }

  Instruction inst;
  inst.out = ParseArgument(view.substr(out_open + 1, out_close - out_open - 1));
  inst.op = ParseOperation(view.substr(out_close + 1, args_open - out_close - 1));

  std::string_view args = view.substr(args_open + 1, args_close - args_open - 1);
  std::size_t pos = 0;
  while (pos < args.size()) {
    const std::size_t comma = args.find(',', pos);
    const std::string_view token =
        comma == std::string_view::npos ? args.substr(pos) : args.substr(pos, comma - pos);
    if (!token.empty()) {
      inst.in.push_back(ParseArgument(token));
    }
    if (comma == std::string_view::npos) {
      break;
    }
    pos = comma + 1;
  }

  if (inst.in.empty()) {
    throw std::runtime_error("instruction without args");
  }

  return inst;
}

Device::Argument Device::ParseArgument(std::string_view token) {
  const std::size_t c1 = token.find(':');
  if (c1 == std::string_view::npos) {
    throw std::runtime_error("invalid argument");
  }
  const std::size_t c2 = token.find(':', c1 + 1);

  Argument arg{};
  const std::string_view t = token.substr(0, c1);
  if (t == "i8") {
    arg.type = Argument::Type::kI8;
  } else if (t == "u8") {
    arg.type = Argument::Type::kU8;
  } else if (t == "i16") {
    arg.type = Argument::Type::kI16;
  } else if (t == "u16") {
    arg.type = Argument::Type::kU16;
  } else if (t == "i32") {
    arg.type = Argument::Type::kI32;
  } else if (t == "u32") {
    arg.type = Argument::Type::kU32;
  } else if (t == "f32") {
    arg.type = Argument::Type::kF32;
  } else {
    throw std::runtime_error("unknown type");
  }

  arg.begin = static_cast<std::size_t>(ParseLong(token.substr(c1 + 1, c2 - c1 - 1)));
  if (c2 == std::string_view::npos) {
    arg.end = arg.begin + TypeSize(arg.type);
  } else {
    arg.end = static_cast<std::size_t>(ParseLong(token.substr(c2 + 1)));
  }

  if (arg.end < arg.begin) {
    throw std::runtime_error("invalid range");
  }

  return arg;
}

Device::Operation Device::ParseOperation(std::string_view token) {
  if (token == "add") {
    return Operation::kAdd;
  }
  if (token == "sub") {
    return Operation::kSub;
  }
  if (token == "mul") {
    return Operation::kMul;
  }
  if (token == "div") {
    return Operation::kDiv;
  }
  if (token == "mod") {
    return Operation::kMod;
  }
  throw std::runtime_error("unknown operation");
}

std::size_t Device::TypeSize(Argument::Type type) {
  switch (type) {
    case Argument::Type::kI8:
    case Argument::Type::kU8:
      return 1;
    case Argument::Type::kI16:
    case Argument::Type::kU16:
      return 2;
    case Argument::Type::kI32:
    case Argument::Type::kU32:
    case Argument::Type::kF32:
      return 4;
  }
  return 1;
}

bool Device::IsFloat(Argument::Type type) {
  return type == Argument::Type::kF32;
}

double Device::ReadValue(const std::vector<uint8_t>& lram, const Argument& arg,
                         std::size_t index) {
  const std::size_t elem = TypeSize(arg.type);
  const std::size_t offset = arg.begin + index * elem;
  if (offset + elem > lram.size() || offset + elem > arg.end) {
    return 0.0;
  }

  switch (arg.type) {
    case Argument::Type::kI8:
      return static_cast<double>(static_cast<int8_t>(lram[offset]));
    case Argument::Type::kU8:
      return static_cast<double>(lram[offset]);
    case Argument::Type::kI16: {
      int16_t v = 0;
      std::memcpy(&v, lram.data() + offset, sizeof(v));
      return static_cast<double>(v);
    }
    case Argument::Type::kU16: {
      uint16_t v = 0;
      std::memcpy(&v, lram.data() + offset, sizeof(v));
      return static_cast<double>(v);
    }
    case Argument::Type::kI32: {
      int32_t v = 0;
      std::memcpy(&v, lram.data() + offset, sizeof(v));
      return static_cast<double>(v);
    }
    case Argument::Type::kU32: {
      uint32_t v = 0;
      std::memcpy(&v, lram.data() + offset, sizeof(v));
      return static_cast<double>(v);
    }
    case Argument::Type::kF32: {
      float v = 0;
      std::memcpy(&v, lram.data() + offset, sizeof(v));
      return static_cast<double>(v);
    }
  }

  return 0.0;
}

void Device::WriteValue(std::vector<uint8_t>& lram, const Argument& arg,
                        std::size_t index, double value) {
  const std::size_t elem = TypeSize(arg.type);
  const std::size_t offset = arg.begin + index * elem;
  if (offset + elem > arg.end) {
    return;
  }
  if (offset + elem > lram.size()) {
    lram.resize(offset + elem, 0);
  }

  switch (arg.type) {
    case Argument::Type::kI8: {
      const int8_t v = static_cast<int8_t>(std::llround(value));
      lram[offset] = static_cast<uint8_t>(v);
      return;
    }
    case Argument::Type::kU8: {
      const uint8_t v = static_cast<uint8_t>(std::llround(value));
      lram[offset] = v;
      return;
    }
    case Argument::Type::kI16: {
      const int16_t v = static_cast<int16_t>(std::llround(value));
      std::memcpy(lram.data() + offset, &v, sizeof(v));
      return;
    }
    case Argument::Type::kU16: {
      const uint16_t v = static_cast<uint16_t>(std::llround(value));
      std::memcpy(lram.data() + offset, &v, sizeof(v));
      return;
    }
    case Argument::Type::kI32: {
      const int32_t v = static_cast<int32_t>(std::llround(value));
      std::memcpy(lram.data() + offset, &v, sizeof(v));
      return;
    }
    case Argument::Type::kU32: {
      const uint32_t v = static_cast<uint32_t>(std::llround(value));
      std::memcpy(lram.data() + offset, &v, sizeof(v));
      return;
    }
    case Argument::Type::kF32: {
      const float v = static_cast<float>(value);
      std::memcpy(lram.data() + offset, &v, sizeof(v));
      return;
    }
  }
}

double Device::Apply(Operation op, double lhs, double rhs, bool integral) {
  switch (op) {
    case Operation::kAdd:
      return lhs + rhs;
    case Operation::kSub:
      return lhs - rhs;
    case Operation::kMul:
      return lhs * rhs;
    case Operation::kDiv:
      if (rhs == 0) {
        return 0;
      }
      return integral ? static_cast<double>(static_cast<long long>(lhs) /
                                            static_cast<long long>(rhs))
                      : lhs / rhs;
    case Operation::kMod:
      if (rhs == 0) {
        return 0;
      }
      if (integral) {
        return static_cast<double>(static_cast<long long>(lhs) %
                                   static_cast<long long>(rhs));
      }
      return std::fmod(lhs, rhs);
  }
  return 0;
}

void Device::Execute(std::size_t unit) {
  Unit& u = units_.at(unit);

  std::stringstream program(u.pram);
  std::string line;
  while (std::getline(program, line)) {
    if (TrimSpaces(line).empty()) {
      continue;
    }

    Instruction inst{};
    try {
      inst = ParseInstruction(line);
    } catch (...) {
      continue;
    }

    const std::size_t out_size = TypeSize(inst.out.type);
    std::size_t width = (inst.out.end - inst.out.begin) / out_size;

    for (const Argument& in : inst.in) {
      const std::size_t in_size = TypeSize(in.type);
      const std::size_t in_width = (in.end - in.begin) / in_size;
      width = std::min(width, in_width);
    }

    for (std::size_t i = 0; i < width; ++i) {
      double acc = ReadValue(u.lram, inst.in[0], i);
      for (std::size_t j = 1; j < inst.in.size(); ++j) {
        const double rhs = ReadValue(u.lram, inst.in[j], i);
        const bool integral = !IsFloat(inst.in[j].type);
        acc = Apply(inst.op, acc, rhs, integral);
      }
      WriteValue(u.lram, inst.out, i, acc);
    }
  }
}

}  // namespace mycpu
