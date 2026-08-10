#include <algorithm>
#include <iostream>
#include <set>
#include <string>
#include <utility>
#include <vector>

enum class ColorType { Foreground, Background };

struct Color {
  int r;
  int g;
  int b;
  bool operator<(const Color &other) const {
    if (r != other.r)
      return r < other.r;
    if (g != other.g)
      return g < other.g;
    return b < other.b;
  }

  bool valid() const { return r >= 0 && g >= 0 && b >= 0; }

  Color() : r(-1), g(-1), b(-1) {}
  Color(int red, int green, int blue) : r(red), g(green), b(blue) {}
};

struct ColorPair {
  Color fg;
  Color bg;
  bool operator<(const ColorPair &other) const {
    if (fg < other.fg)
      return true;
    if (other.fg < fg)
      return false;
    return bg < other.bg;
  }

  ColorPair operator|(const ColorPair &other) const {
    ColorPair result = *this;
    if (other.fg.valid() && !fg.valid()) {
      result.fg = other.fg;
    }
    if (other.bg.valid() && !bg.valid()) {
      result.bg = other.bg;
    }
    return result;
  }

  void operator|=(const ColorPair &other) {
    if (other.fg.valid() && !fg.valid()) {
      fg = other.fg;
    }
    if (other.bg.valid() && !bg.valid()) {
      bg = other.bg;
    }
  }

  bool valid() const { return fg.valid() || bg.valid(); }

  ColorPair() : fg(), bg() {}
  ColorPair(const Color &foreground, const Color &background)
      : fg(foreground), bg(background) {}
};

struct ColorCommand {
  int paletteIndex;
  size_t startIndex;
  size_t endIndex;
};

std::string colorToHex(const Color &color) {
  if (!color.valid()) {
    return "#nan"; // default to black if color is invalid
  }
  char hex[8];
  snprintf(hex, sizeof(hex), "#%02X%02X%02X", color.r, color.g, color.b);
  return std::string(hex);
}

std::pair<ColorType, Color> parseANSIColor(const char *ansiCode) {
  ColorType colorType;
  Color color = {-1, -1, -1};

  if (ansiCode[0] == '3') {
    colorType = ColorType::Foreground;
  } else if (ansiCode[0] == '4') {
    colorType = ColorType::Background;
  } else {
    throw std::invalid_argument("Invalid ANSI color code");
  }

  sscanf(ansiCode + 1, "8;2;%d;%d;%dm", &color.r, &color.g, &color.b);
  return std::make_pair(colorType, color);
}

bool isANSIResetCode(const std::string &ansiString, size_t index) {
  return (ansiString[index] == '\033' && ansiString[index + 1] == '[' &&
          ansiString[index + 2] == '0') ||
         (ansiString[index] == '\033' && ansiString[index + 1] == '[' &&
          ansiString[index + 2] == 'm');
}

bool isANSIColorCode(const std::string &ansiString, size_t index) {
  return (ansiString[index] == '\033' && ansiString[index + 1] == '[' &&
          (ansiString[index + 2] == '3' || ansiString[index + 2] == '4')) ||
         (isANSIResetCode(ansiString, index) && ansiString[index + 3] == ';' &&
          (ansiString[index + 4] == '3' || ansiString[index + 4] == '4'));
}

bool isANSIEscapeCode(const std::string &ansiString, size_t index) {
  return (ansiString[index] == '\033' && ansiString[index + 1] == '[');
}

size_t skipUtf8Char(const std::string &str, size_t i) {
  unsigned char c = str[i];

  if (c < 0x80) // ASCII (1 byte)
    return i + 1;
  else if ((c & 0xE0) == 0xC0) // 2 bytes
    return i + 2;
  else if ((c & 0xF0) == 0xE0) // 3 bytes
    return i + 3;
  else if ((c & 0xF8) == 0xF0) // 4 bytes
    return i + 4;

  return i + 1; // invalid UTF-8 byte
}

std::set<ColorPair> getPaletteFromANSIString(const std::string &ansiString) {
  std::set<ColorPair> palette;
  bool lastCorrect = false;
  ColorPair lastColorPair;
  for (size_t i = 0; i < ansiString.size(); ++i) {
    if (isANSIColorCode(ansiString, i)) {
      ColorPair colorPair = ColorPair();
      if (isANSIResetCode(ansiString, i)) {
        lastColorPair = ColorPair();
        lastCorrect = false;
        while (i < ansiString.size() && ansiString[i] != ';') {
          ++i;
        }
        i -= 1; // Move back to ensure next code is processed correctly
      }
      auto [colorType, color] = parseANSIColor(ansiString.c_str() + i + 2);
      if (colorType == ColorType::Foreground) {
        colorPair.fg = color;
      } else {
        colorPair.bg = color;
      }
      if (lastCorrect) {
        colorPair |= lastColorPair;
        palette.insert(colorPair);
      }
      lastCorrect = true;
      lastColorPair = colorPair | lastColorPair;
      // Move the index to the end of the ANSI color code
      while (i < ansiString.size() && ansiString[i] != 'm') {
        ++i;
      }
    } else {
      if (lastCorrect) {
        palette.insert(lastColorPair);
      }
      if (isANSIResetCode(ansiString, i)) {
        lastColorPair = ColorPair();
      }
      lastCorrect = false;
    }
  }
  return palette;
}

std::string getAlphaNvimPalette(const std::set<ColorPair> &palette) {
  std::string alphaPalette = "";
  for (size_t i = 0; i < palette.size(); ++i) {
    const ColorPair colorPair = *std::next(palette.begin(), i);
    const Color &fgColor = colorPair.fg;
    const Color &bgColor = colorPair.bg;
    alphaPalette +=
        "vim.api.nvim_set_hl(0, \"AlphaHeader" + std::to_string(i) + "\", { ";
    if (fgColor.r != -1) {
      alphaPalette += "fg = \"#" + colorToHex(fgColor).substr(1) + "\", ";
    }
    if (bgColor.r != -1) {
      alphaPalette += "bg = \"#" + colorToHex(bgColor).substr(1) + "\", ";
    }
    alphaPalette += "});\n";
  }
  return alphaPalette;
}

std::vector<ColorCommand> getPaletteCommands(const std::set<ColorPair> &palette,
                                             std::string ansiString) {
  std::vector<ColorCommand> commands = {
      {-1, 0, 0} // initial command for new line
  };
  std::string alphaPalette = "";
  bool lastCorrect = false;
  ColorPair lastColorPair = ColorPair();
  size_t index = 0;
  for (size_t i = 0; i < ansiString.size(); ++i) {
    if (isANSIColorCode(ansiString, i)) {
      ColorPair colorPair = ColorPair();
      if (isANSIResetCode(ansiString, i)) {
        lastColorPair = ColorPair();
        lastCorrect = false;
        while (i < ansiString.size() && ansiString[i] != ';') {
          ++i;
        }
        i -= 1; // Move back to ensure next code is processed correctly
      }
      auto [colorType, color] = parseANSIColor(ansiString.c_str() + i + 2);
      if (colorType == ColorType::Foreground) {
        colorPair.fg = color;
      } else {
        colorPair.bg = color;
      }
      if (lastCorrect) {
        colorPair |= lastColorPair;
        ColorCommand command;
        command.paletteIndex =
            std::distance(palette.begin(), palette.find(colorPair));
        command.startIndex = index;
        command.endIndex = 0; // will be set later
        commands.push_back(command);
        lastCorrect = false;
      } else {
        lastCorrect = true;
        if (!commands.empty() && commands.back().endIndex == 0) {
          commands.back().endIndex = index;
        }
      }
      lastColorPair = colorPair | lastColorPair;
      // Move the index to the end of the ANSI color code
      while (i < ansiString.size() && ansiString[i] != 'm') {
        ++i;
      }
    } else {
      // Advance from one UTF-8 character to the next, which may be more than
      // one byte
      if (lastCorrect) {
        ColorCommand command;
        command.paletteIndex =
            std::distance(palette.begin(), palette.find(lastColorPair));
        command.startIndex = index;
        command.endIndex = 0; // will be set later
        commands.push_back(command);
      }

      if (!isANSIEscapeCode(ansiString, i)) {
        index++;
      }
      lastCorrect = false;
      // lastColorPair = ColorPair();
      if (ansiString[i] == '\n' || isANSIResetCode(ansiString, i)) {
        if (!commands.empty() && commands.back().endIndex == 0) {
          commands.back().endIndex = index;
        }
      }
      if (isANSIResetCode(ansiString, i)) {
        lastColorPair = ColorPair();
        // Skip the reset code
      }
      if (isANSIEscapeCode(ansiString, i)) {
        while (i < ansiString.size() && ansiString[i] != 'm') {
          ++i;
        }
      }
      if (ansiString[i] == '\n') {
        ColorCommand command;
        command.paletteIndex = -1;
        commands.push_back(command);
        index = 0;
      }
      // i = skipUtf8Char(ansiString, i) - 1;
    }
  }
  return commands;
}

std::string getAlphaNvimCommands(const std::vector<ColorCommand> &commands) {
  std::string alphaCommands = "";
  bool firstCommand = true;
  for (const auto &command : commands) {
    if (command.paletteIndex == -1) {
      if (!firstCommand) {
        alphaCommands += "})\n\n";
      }
      firstCommand = false;
      alphaCommands += "table.insert(header_hl, {\n";
      continue;
    }
    alphaCommands += "{ \"AlphaHeader" + std::to_string(command.paletteIndex) +
                     "\", " + std::to_string(command.startIndex) + ",  " +
                     std::to_string(command.endIndex) + " },\n";
  }
  alphaCommands += "})\n";
  return alphaCommands;
}

std::string ansiToUTF8(const std::string &ansiString) {
  std::string utf8String;
  for (size_t i = 0; i < ansiString.size(); ++i) {
    if (isANSIEscapeCode(ansiString, i)) {
      while (i < ansiString.size() && ansiString[i] != 'm') {
        ++i;
      }
    } else {
      // Copy the character to the UTF-8 string
      utf8String += ansiString[i];
    }
  }
  return utf8String;
}

std::string UTF8ToAlphaNvim(std::string utf8String) {
  // Add [[ and ]], around each line of the UTF-8 string to make it a valid Lua
  // string literal
  for (size_t i = 0; i < utf8String.size(); ++i) {
    if (utf8String[i] == '\n') {
      utf8String.insert(i, "]],");
      utf8String.insert(i + 4, "[[");
      i += 6; // Move past the inserted characters
    }
  }
  return "[[" + utf8String + "]]";
}

std::size_t lineCount(const std::string &s) {
  if (s.empty())
    return 0;
  return std::count(s.begin(), s.end(), '\n') + 1;
}

int main(int argc, char **argv) {
  std::string input;

  if (argc > 1) {
    input = argv[1]; // command line argument
  } else if (!std::cin.eof()) {
    // Read from standard input with \0 as delimiter
    std::getline(std::cin, input, '\0');
  }
  // std::cout << input << std::endl;
  auto palette = getPaletteFromANSIString(input);
  std::string alphaPalette = getAlphaNvimPalette(palette);
  auto commands = getPaletteCommands(palette, input);
  std::string alphaCommands = getAlphaNvimCommands(commands);
  std::string alphaHeader = UTF8ToAlphaNvim(ansiToUTF8(input));
  std::cout << "local header_hl = {}\n" << alphaPalette << std::endl;
  std::cout << alphaCommands << std::endl;
  std::cout << "return {" << std::endl;
  std::cout << "val = {" << std::endl;
  std::cout << alphaHeader << std::endl;
  std::cout << "}," << std::endl;
  std::cout << "opts = { hl = header_hl }," << std::endl;
  std::cout << "height = " << lineCount(input) << "," << std::endl;
  std::cout << "}" << std::endl;
  return 0;
}
