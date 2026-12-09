#include <iostream>
#include <string.h>
#include <iomanip>
#include <sodium.h>
#include <fstream>
#include <sstream>

std::string getFirstFourHexDigitsOfHash(const std::string &message);
int main(const int argc, const char * const argv[])
{
  if (sodium_init() == -1){
    return 1;
  }

  if (argc != 2){
    std::cerr << "Usage: " << argv[0] << " <pathToHtmlFile>" << std::endl;
    return 2;
  }
  auto pathToHtmlFile = argv[1];    
  // read original document
  std::ifstream inputFile(pathToHtmlFile);   

  if (!inputFile){
    std::cerr << "ERROR: cannot open " << pathToHtmlFile << std::endl;
    return 3;
  }

  /// AI-USAGE[0]: Asked for a way to read a html file as a String. Claude came up with this. 
  // read original file, hash and get first 4 hex digits.
  std::stringstream fileContent;
  fileContent << inputFile.rdbuf(); // whole file into one stream  (like File.ReadAllText() in C#). rdbuf points to the filestreams internal buffer which contains all the filebytes.
  const std::string originalMessage = fileContent.str(); // whole file as one string

  const std::string firstFourHexDigitsOfOriginalHash = getFirstFourHexDigitsOfHash(originalMessage);  
  std::cout << "First 4 hex digitis of the original document:" << firstFourHexDigitsOfOriginalHash << std::endl;

  // prepare the new fake document
  std::string fakeMessage = originalMessage; // copy original
  const size_t amountPosition = fakeMessage.find("100"); // where is the amount 
  fakeMessage.replace(amountPosition, 3, "200"); // position, amount of chars and the value
  
  // brute force attempt (2nd preimage attack)   
  size_t counter = 0; 
  while(true){         
    
    fakeMessage.append("\t"); // leon angerer recommended to append multiple tabulators in a conversation because they are invisible to the browser and even editior to some extend
    const std::string firstFourHexDigitsOfFakeHash = getFirstFourHexDigitsOfHash(fakeMessage);

    if(firstFourHexDigitsOfFakeHash == firstFourHexDigitsOfOriginalHash){ 
      std::cout << "Fake hash (first 4 hex digits):" << firstFourHexDigitsOfFakeHash << std::endl;
      std::cout << "Tries: " << counter << std::endl;
      std::cout << "Fake document: " << std::endl;
      std::cout << fakeMessage << std::endl;
      
      std::ofstream outputFile("fake.html");
      outputFile << fakeMessage;

      return 0;
    }
    counter++;
  }  

  return 0;
}

/// @brief function that hashes the string and returns the first 4 hex digits of the hash
/// @param message 
/// @return string containing the first four hex digits.
std::string getFirstFourHexDigitsOfHash(const std::string &message){  
  unsigned char hash[crypto_hash_sha256_BYTES];
  crypto_hash_sha256(hash, reinterpret_cast<const unsigned char*>(message.c_str()), message.size());

  /// https://doc.libsodium.org/helpers see for definition
  /// 4 bit for one hex digit. 4x4 = 16 bits for the 4 hex digits which are 2bytes.     
  /// 1. where to write to (char[]), 2. size of char[], 3. bytes to convert (binary), 4. how much bytes (2)
  char firstFourHexDigits[5]; // 4 hex digits + end of string
  sodium_bin2hex(firstFourHexDigits, sizeof firstFourHexDigits, hash, 2); // 2 bytes = 4 hex digits
  return firstFourHexDigits;
}