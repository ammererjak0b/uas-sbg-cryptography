#include <iostream>
#include <string.h>
#include <iomanip>
#include <sodium.h>
#include <fstream>
#include <sstream>
#include <map>

std::string getFirstFourHexDigitsOfHash(const std::string &message);
bool isCollisionFound(const std::string &originalStart, const std::string &originalEnd, const std::string &fakeStart, const std::string &fakeEnd);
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
  
  /// AI-USAGE[1] Claude Sonnet 5.5: I asked if I could just edit the original string and we had a brief discussion how to do it. 
  /// In this discussion Claude came up with the idea of using the counter as a edit in the loop until we find a collison. 
  // prepare the new fake document
  std::string fakeMessage = originalMessage; // copy original
  const size_t amountPosition = fakeMessage.find("100"); // where is the amount 
  fakeMessage.replace(amountPosition, 3, "200"); // position, amount of chars and the value

  const size_t commentPosition = fakeMessage.find("</body>"); // the invisible comment goes in front of the body (does not matter if its the fake or real cause only amount is changed)
  
  const std::string originalStart = originalMessage.substr(0, commentPosition); // everything before the comment
  const std::string originalEnd = originalMessage.substr(commentPosition); // everything after the comment

  const std::string fakeStart = fakeMessage.substr(0, commentPosition); // everything before the comment
  const std::string fakeEnd = fakeMessage.substr(commentPosition); // everything after the comment

  if(!(isCollisionFound(originalStart, originalEnd, fakeStart, fakeEnd))){
    std::cerr << "ERROR: Could not find a collision." << std::endl;
    return 4;
  }   
  return 0;
}

/// @brief due to reusing the hash 4 bytes from prio task 01 here multiple times, I outsourced that into a function.
/// @param message 
/// @return string containing the first four hex digits.
std::string getFirstFourHexDigitsOfHash(const std::string &message){  
  unsigned char hash[crypto_hash_sha256_BYTES];
  crypto_hash_sha256(hash, reinterpret_cast<const unsigned char*>(message.c_str()), message.size());

  char firstFourHexDigits[5]; // 4 hex digits + end of string
  sodium_bin2hex(firstFourHexDigits, sizeof firstFourHexDigits, hash, 2); // 2 bytes = 4 hex digits
  return firstFourHexDigits;
}

/// @brief in this function we check for collision. `2¹⁶ / 2` = 2⁸ which are 256 tries due to abusing the birthday paradox. (which is way less then the prio 2^16)
/// @brief Both documents (original and fake) are free to choose which makes it much easier to forge an attack. 
/// @param originalStart 
/// @param originalEnd 
/// @param fakeStart 
/// @param fakeEnd 
/// @return if successfull and collison was found return true (due to infinite loop it ends only when a collision is found.)
bool isCollisionFound(const std::string &originalStart, const std::string &originalEnd, const std::string &fakeStart, const std::string &fakeEnd){
  std::map<std::string, std::string> originalDict;
  std::map<std::string, std::string> fakeDict; 

  /// brute force attempt until a collison happens. Look at docs for Birthday Attack explaination. 
  size_t counter = 0; // counter, which also acts as the edit in the comment like in Tasak 01  
  while(true){
    
    const std::string originalMessageWithComment = originalStart + "<!-- " + std::to_string(counter) + " -->" + originalEnd; 
    const std::string originalHash = getFirstFourHexDigitsOfHash(originalMessageWithComment); 
    originalDict[originalHash] = originalMessageWithComment; // insert before the check, so the same counter on both sides also counts

    if(fakeDict.count(originalHash) == 1){ // .count returns 1 if the key exists in fake dict and 0 if it doesnt: https://en.cppreference.com/cpp/container/map/count      
      std::cout << "SUCCESS: Collision found: original hash was found in fakeDict: " << originalHash << std::endl;
      std::cout << "Tries per side: " << counter << std::endl;

      std::ofstream originalFile("original.html");
      originalFile << originalMessageWithComment;

      std::ofstream fakeFile("fake.html");
      fakeFile << fakeDict[originalHash];

      return true;
    }

    // same as above but the other way around
    const std::string fakeMessageWithComment = fakeStart + "<!-- " + std::to_string(counter) + " -->" + fakeEnd; 
    const std::string fakeHash = getFirstFourHexDigitsOfHash(fakeMessageWithComment); 
    fakeDict[fakeHash] = fakeMessageWithComment;    
    
    if(originalDict.count(fakeHash) > 0){  // .count returns 1 if the key exists in fake dict and 0 if it doesnt: https://en.cppreference.com/cpp/container/map/count      
      std::cout << "SUCCESS: Collision found: fake Hash was found in originalDict: " << fakeHash << std::endl;
      std::cout << "Tries per side: " << counter << std::endl;
      
      std::ofstream originalFile("original.html");
      originalFile << originalDict[fakeHash];
      
      std::ofstream fakeFile("fake.html");
      fakeFile << fakeMessageWithComment;
      
      return true;
    }    
    counter++;
  }
}