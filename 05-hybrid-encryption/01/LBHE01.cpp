#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <gmpxx.h>
#include <sodium.h>
#include "dbghelp.h"
/*
  AUTHOR: Jakob Ammerer
  TODO: Diffie-Hellman key exchange, SHA-256 session key, AES-256-GCM encrypt (server) and decrypt (client)
  SOURCES:
    - [0]: https://doc.libsodium.org/secret-key_cryptography/aead/aes-256-gcm (AES-256-GCM encrypt, decrypt) both functions mostly done based off of this.
    - [1]: https://doc.libsodium.org/advanced/sha-2_hash_function (crypto_hash_sha256)
    - [2]: Discussion with Andreas Unterweger about the genSessionKey function. I was unsure of the exact procedure
             - how the shared session process should theoretically work.

  AI-USAGE Claude Sonnet 5.5
    -[AI-0]: Console Output (Usage statements) & the else with all the options (and TODO line)
    -[AI-1]: Argument checks (argc) and exit codes in main.
    -[AI-2]: Explanations of reinterpret_cast vs. static_cast (bc. i forgot) and the GCM authentication tag
    -[AI-3]: Debugging and test runs (missing const in declaration, wrong exit codes, crash without arguments).

  -Notes: The applications functionality was verified by Task02 together with Leon Angerer.
*/

const char *const g_as_text = "\
  f7e1a085d69b3ddecbbcab5c36b857b97994afbbfa3aea82f\
  9574c0b3d0782675159578ebad4594fe67107108180b44916\
  7123e84c281613b7cf09328cc8a6e13c167a8b547c8d28e0a\
  3ae1e2bb3a675916ea37f0bfa213562f1fb627a01243bcca4\
  f1bea8519089a883dfe15ae59f06928b665e807b552564014\
  c3bfecf492a";
const mpz_class g(g_as_text, 16);

const char *const p_as_text = "\
  fd7f53811d75122952df4a9c2eece4e7f611b7523cef4400c\
  31e3f80b6512669455d402251fb593d8d58fabfc5f5ba30f6\
  cb9b556cd7813b801d346ff26660b76b9950a5a49f9fe8047\
  b1022c24fbba9d7feb7c61bf83b57e7c6a8a6150f04fb83f6\
  d3c51ec3023554135a169132f675f3ae2b61d72aeff222031\
  99dd14801c7";
const mpz_class p(p_as_text, 16);

const unsigned char nonce[crypto_aead_aes256gcm_NPUBBYTES] = {0};

bool hexStringToArray(const std::string &hex_string, unsigned char array[], const size_t array_size);
void generatePartialKey(const std::string &secretName, const std::string &publicName);
void generateSessionKey(const std::string &otherPartialText, const std::string &mySecretText);
bool serverEncrypt(const std::string &message, const std::string &keyHex);
bool clientDecrypt(const std::string &ciphertextHex, const std::string &keyHex);

int main(const int argc, const char *const argv[])
{
  if (sodium_init() == -1)
  {
    return 1;
  }

  if (argc < 2)
  { // no operation given
    // [AI-0]
    std::cerr << "Usage: " << argv[0] << " <operation> [<operand 1> <operand 2>]" << std::endl;
    std::cerr << "  ServerGeneratePartialKey" << std::endl;
    std::cerr << "  ClientGeneratePartialKey" << std::endl;
    std::cerr << "  ServerGenerateSessionKey <C> <x>" << std::endl;
    std::cerr << "  ClientGenerateSessionKey <S> <y>" << std::endl;
    std::cerr << "  ServerEncrypt <message> <key>" << std::endl;
    std::cerr << "  ClientDecrypt <ciphertext> <key>" << std::endl;
    return 2;
  }

  std::string method = argv[1];

  if (method == "ServerGeneratePartialKey")
  {
    generatePartialKey("x", "S");
  }
  else if (method == "ClientGeneratePartialKey")
  {
    generatePartialKey("y", "C");
  }
  else if (method == "ServerGenerateSessionKey" && argc == 4)
  {
    std::string otherPartial = argv[2];
    std::string mySecret = argv[3];
    generateSessionKey(otherPartial, mySecret);
  }
  else if (method == "ClientGenerateSessionKey" && argc == 4)
  {
    std::string myPartial = argv[2];
    std::string theirSecret = argv[3];
    generateSessionKey(myPartial, theirSecret);
  }
  else if (method == "ServerEncrypt" && argc == 4)
  {
    std::string msg = argv[2];
    std::string key = argv[3];

    if (!serverEncrypt(msg, key))
    {
      return 3;
    }
  }
  else if (method == "ClientDecrypt" && argc == 4)
  {
    std::string cipher = argv[2];
    std::string key = argv[3];

    if (!clientDecrypt(cipher, key))
    {
      return 4;
    }
  }
  else
  {
    // [AI-0]
    std::cerr << "Usage: " << argv[0] << " <operation> [<operand 1> <operand 2>]" << std::endl;
    std::cerr << "  ServerGeneratePartialKey" << std::endl;
    std::cerr << "  ClientGeneratePartialKey" << std::endl;
    std::cerr << "  ServerGenerateSessionKey <C> <x>" << std::endl;
    std::cerr << "  ClientGenerateSessionKey <S> <y>" << std::endl;
    std::cerr << "  ServerEncrypt <message> <key>" << std::endl;
    std::cerr << "  ClientDecrypt <ciphertext> <key>" << std::endl;
    return 3;
  }
  return 0;
}

bool hexStringToArray(const std::string &hex_string, unsigned char array[], const size_t array_size) // from the assignment
{
  if (hex_string.length() != 2 * array_size) // 2 hex chars = 1 byte
    return false;
  for (size_t i = 0; i < array_size; i++)
  {
    const std::string str_part(hex_string.c_str() + 2 * i, 2); // 2 chars = 1 byte
    try
    {
      const auto byte = std::stoul(str_part, nullptr, 16); // base 16
      array[i] = byte;
    }
    catch (...)
    {
      return false;
    }
  }
  return true;
}

// for client and server
void generatePartialKey(const std::string &secretName, const std::string &publicName)
{

  // copied from assignment
  gmp_randstate_t prngState;
  gmp_randinit_default(prngState);
  gmp_randseed_ui(prngState, time(nullptr));

  mpz_class secret;

  do
  {
    mpz_urandomm(secret.get_mpz_t(), prngState, p.get_mpz_t());
  } while (secret == 0);

  mpz_class partialKey;
  mpz_powm(partialKey.get_mpz_t(), g.get_mpz_t(), secret.get_mpz_t(), p.get_mpz_t()); // g^secret mod p

  std::cout << secretName << ": " << secret << std::endl;
  std::cout << publicName << ": " << partialKey << std::endl;
}

// his partialKey merged with my secret gives our shared key (and due to arithmetic of multipl. groups) => the same occours for the other way around
// Server: C, x
// Client: S, y
//[2]
void generateSessionKey(const std::string &otherPartialText, const std::string &mySecretText)
{

  mpz_class otherPartial(otherPartialText, 10);
  mpz_class mySecret(mySecretText, 10);
  mpz_class sharedSession;

  mpz_powm(sharedSession.get_mpz_t(), otherPartial.get_mpz_t(), mySecret.get_mpz_t(), p.get_mpz_t()); // otherPartial^mySecret mod p

  const std::string sharedText = sharedSession.get_str();

  unsigned char sessionKey[crypto_hash_sha256_BYTES]; // 256 bit

  //[1]
  crypto_hash_sha256(sessionKey, reinterpret_cast<const unsigned char *>(sharedText.c_str()), sharedText.length()); // from signature lab: reinterpret keeps bytes, and cats in diffrent type

  // print each byte as 2 hex chars // setw set width to 2, setfill fill empty wiht 0
  for (const unsigned char byte : sessionKey)
  {
    std::cout << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(byte); // copied from LB00a (Signature lab)
  }
  std::cout << std::endl;
}

// [0] code comes mostly from the libsodium doc.
bool serverEncrypt(const std::string &message, const std::string &keyHex)
{

  unsigned char key[crypto_aead_aes256gcm_KEYBYTES];
  if (!hexStringToArray(keyHex, key, sizeof key))
  {
    std::cerr << "Invalid key" << std::endl;
    return false;
  }

  std::vector<unsigned char> ciphertext(message.length() + crypto_aead_aes256gcm_ABYTES); // [AI-2]
  unsigned long long ciphertextLength;

  crypto_aead_aes256gcm_encrypt(ciphertext.data(), &ciphertextLength,
                                reinterpret_cast<const unsigned char *>(message.c_str()), message.length(),
                                nullptr, 0, // no additional data
                                nullptr, nonce, key);

  for (const unsigned char byte : ciphertext)
  {
    std::cout << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(byte);
  }
  std::cout << std::endl;

  return true;
}

bool clientDecrypt(const std::string &ciphertextHex, const std::string &keyHex)
{ // decrypt and print

  unsigned char key[crypto_aead_aes256gcm_KEYBYTES];
  if (!hexStringToArray(keyHex, key, sizeof key))
  {
    std::cerr << "Invalid key" << std::endl;
    return false;
  }

  std::vector<unsigned char> ciphertext(ciphertextHex.length() / 2); // 2 hex chars is one byte so we make it half as long as the hex text.
  if (ciphertext.size() < crypto_aead_aes256gcm_ABYTES || !hexStringToArray(ciphertextHex, ciphertext.data(), ciphertext.size()))
  { // check if too short or if its not hex
    std::cerr << "Invalid ciphertext" << std::endl;
    return false;
  }

  // [0]:
  std::vector<unsigned char> message(ciphertext.size() - crypto_aead_aes256gcm_ABYTES); // [AI-2]
  unsigned long long messageLength;

  if (crypto_aead_aes256gcm_decrypt(message.data(), &messageLength, // output
                                    nullptr,
                                    ciphertext.data(), ciphertext.size(), // input
                                    nullptr, 0,
                                    nonce, key) != 0) // return is status if 0 its ok
  {
    std::cerr << "Decryption failed" << std::endl;
    return false;
  }

  std::cout << std::string(message.begin(), message.end()) << std::endl;

  return true;
}