#include <iostream>
#include <string.h>
#include <iomanip>
#include <sodium.h>
#include <fstream>
#include <sstream>
#include <map>

std::string getFirstFourHexDigitsOfHash(const std::string &message);
bool isCollisionFound(std::string &originalMessage, std::string &fakeMessage);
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
  std::string originalMessage = fileContent.str(); // whole file as one string
  
  // prepare the new fake document
  std::string fakeMessage = originalMessage; // copy original
  const size_t amountPosition = fakeMessage.find("100"); // where is the amount 
  fakeMessage.replace(amountPosition, 3, "200"); // position, amount of chars and the value
 

  if(!(isCollisionFound(originalMessage, fakeMessage))){
    std::cerr << "ERROR: Could not find a collision." << std::endl;
    return 4;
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

/// @brief in this function we check for collision. `2¹⁶ / 2` = 2⁸ which are 256 tries due to abusing the birthday paradox. (which is way less then the prio 2^16)
/// @brief Both documents (original and fake) are free to choose which makes it much easier to forge an attack. 
/// @return if successfull and collison was found return true (due to infinite loop it ends only when a collision is found.)
bool isCollisionFound(std::string &originalMessage, std::string &fakeMessage){
  std::map<std::string, std::string> originalDict;
  std::map<std::string, std::string> fakeDict; 

  /// attempt until a collison happens. Look at docs for Birthday Attack explaination. 
  size_t counter = 0; 
  while(true){

    originalMessage.append("\t"); // leon angerer recommended to append multiple tabulators in a conversation because they are invisible to the browser and even editior to some extend
    const std::string firstFourHexDigitsOfOriginalHash = getFirstFourHexDigitsOfHash(originalMessage); 
    originalDict[firstFourHexDigitsOfOriginalHash] = originalMessage; // insert before the check, so the same counter on both sides also counts

    if(fakeDict.count(firstFourHexDigitsOfOriginalHash) == 1){ // .count returns 1 if the key exists in fake dict and 0 if it doesnt: https://en.cppreference.com/cpp/container/map/count      
      std::cout << "SUCCESS: Collision found: original hash was found in fakeDict: " << firstFourHexDigitsOfOriginalHash << std::endl;
      std::cout << "Tries per side: " << counter << std::endl;

      std::ofstream originalFile("original.html");
      originalFile << originalMessage;

      std::ofstream fakeFile("fake.html");
      fakeFile << fakeDict[firstFourHexDigitsOfOriginalHash];

      return true;
    }

    // same as above but the other way around
    fakeMessage.append("\t"); // leon angerer recommended to append multiple tabulators in a conversation because they are invisible to the browser and even editior to some extend
    const std::string firstFourHexDigitsOfFakeHash = getFirstFourHexDigitsOfHash(fakeMessage); 
    fakeDict[firstFourHexDigitsOfFakeHash] = fakeMessage;    
    
    if(originalDict.count(firstFourHexDigitsOfFakeHash) == 1){  // .count returns 1 if the key exists in original dict and 0 if it doesnt: https://en.cppreference.com/cpp/container/map/count      
      std::cout << "SUCCESS: Collision found: fake Hash was found in originalDict: " << firstFourHexDigitsOfFakeHash << std::endl;
      std::cout << "Tries per side: " << counter << std::endl;
      
      std::ofstream originalFile("original.html");
      originalFile << originalDict[firstFourHexDigitsOfFakeHash];
      
      std::ofstream fakeFile("fake.html");
      fakeFile << fakeMessage;
      
      return true;
    }    
    counter++; 
  }
}