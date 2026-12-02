// The messages of tests/web-channel/vectors.txt, by name, for the display's tests: each test is given the file's path
// as its first argument (tools/run_tests.py) and checks the messages it writes or reads against these bytes.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace zilloscope_test {

class WebVectors {
 public:
  // Reads the file; exits with a message when it cannot (no path, a line that is not hexadecimal).
  WebVectors(int argc, char **argv) {
    if (argc < 2) {
      std::printf("usage: %s <tests/web-channel/vectors.txt>\n", argv[0]);
      std::exit(2);
    }
    std::ifstream file(argv[1]);
    if (!file) {
      std::printf("cannot read %s\n", argv[1]);
      std::exit(2);
    }
    for (std::string line; std::getline(file, line);) {
      if (line.empty() || line[0] == '#')
        continue;
      std::istringstream words(line);
      std::string name, hex, word;
      words >> name;
      while (words >> word)
        hex += word;
      std::vector<uint8_t> bytes;
      for (size_t i = 0; i + 1 < hex.size(); i += 2)
        bytes.push_back(uint8_t(std::stoul(hex.substr(i, 2), nullptr, 16)));
      if (hex.size() % 2 != 0) {
        std::printf("%s: %s: an odd count of hexadecimal digits\n", argv[1], name.c_str());
        std::exit(2);
      }
      this->messages_[name] = bytes;
    }
  }

  // The message of that name; exits when the file has none.
  const std::vector<uint8_t> &operator[](const std::string &name) const {
    auto it = this->messages_.find(name);
    if (it == this->messages_.end()) {
      std::printf("no message %s in the vectors\n", name.c_str());
      std::exit(2);
    }
    return it->second;
  }

 private:
  std::map<std::string, std::vector<uint8_t>> messages_;
};

}  // namespace zilloscope_test
