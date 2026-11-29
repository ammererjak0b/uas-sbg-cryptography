#include <iostream>
#include <string.h>
#include <iomanip>
#include <sodium.h>
#include <fstream>

/*
  Author: Jakob Ammerer
  Sources:
    - [1]: How to print unsigned char array in hex https://stackoverflow.com/questions/10451493/how-to-print-unsigned-char-as-hex-in-c 
  AI-USAGE (Claude Sonnet 5.5)
    - [0]: Discussion on the best way to output the unsigned char array because the initial output was messy. Claude came up with Setfill and Setw functions.
    - [1]: Suggested the first verification clause after asking for a review I did not consider this and was not aware with it. 
    
*/

bool hexStringToArray(const std::string &hex_string, unsigned char array[], const size_t array_size);
int main(const int argc, const char * const argv[])
{
  if (sodium_init() == -1)
    return 1;

  std::string mode; // empty if no argument
  if (argc > 1)
  {
    mode = argv[1];
  } 
  
  // now case senstive cause submission check makefile doesnt know about the std::transform function
  if (argc == 3 && mode == "Sign"){ 
    
    const unsigned char *message = (const unsigned char *)argv[2]; // message: char as message input. Could also use string i think but code was already there from previous. 
    const size_t message_length = strlen(argv[2]);
  
    unsigned char publicKey[crypto_sign_PUBLICKEYBYTES]; // 32 bytes
    unsigned char secretKey[crypto_sign_SECRETKEYBYTES]; // 64 bytes
    crypto_sign_keypair(publicKey, secretKey);

    unsigned char signed_message[crypto_sign_BYTES + message_length];
    unsigned long long signed_message_len;

    crypto_sign(signed_message, &signed_message_len, message, message_length, secretKey);

    std::cout << "Signed message: " << std::hex; // last bytes of signed message is the message in hex
    for (size_t i = 0; i < signed_message_len; i++){ // real length from crypto_sign
      std::cout
        << std::setw(2)                         // [AI-0]: Reserves two slots for the next thing ill print. So e.g "a" will be a0 due to setfill beeing "0"
        << std::setfill('0')                    // [AI-0]: sets padding char for setw "fill empty spots with zeros"
        << static_cast<int>(signed_message[i]); // 2 hex digits per byte
    }    
    std::cout << std::endl;

    std::cout << "Public key: ";
    for (size_t i = 0; i < sizeof publicKey; i++){ // 32 bytes
      std::cout 
        << std::setw(2) 
        << std::setfill('0') 
        << static_cast<int>(publicKey[i]);
    }
    std::cout << std::endl;

  }
  else if(argc == 4 && mode == "Verify"){
    
    const size_t signed_message_len = strlen(argv[2]) / 2; // 2 hex digits = 1 byte
    unsigned char publicKey[crypto_sign_PUBLICKEYBYTES]; // 32 bytes
    unsigned char signed_message[signed_message_len];

    // three conditions guarding against invalid signature
    if (signed_message_len < crypto_sign_BYTES                            // [AI-1] signature is always 64byts, rest is the message 
      || !hexStringToArray(argv[3], publicKey, sizeof publicKey)          // turning public key hex back into bytes. 64chars in hex go in 32bytes come out, if smth wrong with the input in hex e.g theres a g it fails
      || !hexStringToArray(argv[2], signed_message, signed_message_len))  // same for message as public key above. we guard against a corrupt hex 
    {
      std::cout << "Signature invalid." << std::endl;
      return 1;
    }

    unsigned char unsigned_message[signed_message_len - crypto_sign_BYTES]; // output buffer, message without signature
    unsigned long long unsigned_message_len; // filled by crypto_sign_open
    const auto temp = crypto_sign_open(unsigned_message, &unsigned_message_len, signed_message, signed_message_len, publicKey);

    // 0 = valid -1 invalid
    if (temp == 0){
      std::cout << "Signature valid." << std::endl;
    }
    else{
      std::cout << "Signature invalid." << std::endl;
    }
  }
  else
  {
    std::cerr << "Usage: " << argv[0] << " Sign <message>" << std::endl;
    std::cerr << "Usage: " << argv[0] << " Verify <signedMessageHex> <publicKeyHex>" << std::endl;
    return 2;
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
