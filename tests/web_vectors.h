// The messages of tests/web-channel/vectors.txt, by name, for the display's tests: each test is given the file's path
// as its first argument (tools/run_tests.py) and checks the messages it writes or reads against these bytes. The JSON
// payloads come from payloads.txt, next to it.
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
    std::string folder = argv[1];
    const size_t slash = folder.find_last_of("/\\");
    folder = slash == std::string::npos ? "" : folder.substr(0, slash + 1);
    std::ifstream payloads(folder + "payloads.txt");
    for (std::string line; std::getline(payloads, line);) {
      if (line.empty() || line[0] == '#')
        continue;
      const size_t space = line.find_first_of(" \t");
      const size_t json = space == std::string::npos ? std::string::npos : line.find_first_not_of(" \t", space);
      if (json != std::string::npos)
        this->payloads_[line.substr(0, space)] = line.substr(json);
    }
  }

  // The JSON payload of that name, or "" when payloads.txt has none (the test then fails and prints what it wrote).
  std::string payload(const std::string &name) const {
    auto it = this->payloads_.find(name);
    return it == this->payloads_.end() ? std::string() : it->second;
  }

  // Checks a JSON payload the display wrote against payloads.txt; prints it when it differs.
  bool same_payload(const std::string &name, const std::string &written) const {
    if (this->payload(name) == written)
      return true;
    std::printf("payloads.txt %s: the display writes\n%s %s\n", name.c_str(), name.c_str(), written.c_str());
    return false;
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
  std::map<std::string, std::string> payloads_;
};

}  // namespace zilloscope_test
