#pragma once

#include <string>

class PasswordHasher {
public:
  static std::string generateSalt();
  static std::string hashPassword(const std::string &password,
                                  const std::string &salt);
};
