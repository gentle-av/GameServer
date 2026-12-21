#include "db/auth/PasswordHasher.h"
#include <iomanip>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <sstream>

std::string PasswordHasher::generateSalt() {
  unsigned char buffer[16];
  RAND_bytes(buffer, sizeof(buffer));
  std::ostringstream ss;
  for (unsigned char byte : buffer) {
    ss << std::hex << std::setw(2) << std::setfill('0')
       << static_cast<int>(byte);
  }
  return ss.str();
}

std::string PasswordHasher::hashPassword(const std::string &password,
                                         const std::string &salt) {
  std::string input = salt + password;
  unsigned char hash[EVP_MAX_MD_SIZE];
  unsigned int length = 0;
  EVP_MD_CTX *ctx = EVP_MD_CTX_new();
  EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr);
  EVP_DigestUpdate(ctx, input.data(), input.size());
  EVP_DigestFinal_ex(ctx, hash, &length);
  EVP_MD_CTX_free(ctx);
  std::ostringstream ss;
  for (unsigned int i = 0; i < length; ++i) {
    ss << std::hex << std::setw(2) << std::setfill('0')
       << static_cast<int>(hash[i]);
  }
  return ss.str();
}
