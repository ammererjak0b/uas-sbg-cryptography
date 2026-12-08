#include <iostream>
#include <string.h>
#include <iomanip>
#include <sodium.h>
#include <fstream>
#include <sstream>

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

  unsigned char originalHash[crypto_hash_sha256_BYTES];  
  crypto_hash_sha256(originalHash, reinterpret_cast<const unsigned char*>(originalMessage.c_str()), originalMessage.size()); // reinterpret_cast: same bytes in mem as diffrent type
    
  char firstFourHexDigitsOfOriginalHash[5]; // 4 hex digits + end of string  
  /// https://doc.libsodium.org/helpers see for definition
  /// 4 bit for one hex digit. 4x4 = 16 bits for the 4 hex digits which are 2bytes.     
  /// 1. where to write to (char[]), 2. size of char[], 3. bytes to convert (binary), 4. how much bytes (2)
  sodium_bin2hex(firstFourHexDigitsOfOriginalHash, sizeof firstFourHexDigitsOfOriginalHash, originalHash, 2); 
  std::cout << "First 4 hex digitis of the original document:" << firstFourHexDigitsOfOriginalHash << std::endl;

  /// AI-USAGE[1] Claude Sonnet 5.5: I asked if I could just edit the original string and we had a brief discussion how to do it. 
  /// In this discussion Claude came up with the idea of using the counter as a edit in the loop until we find a collison. 
  // prepare the new fake document
  std::string fakeMessage = originalMessage; // copy original
  const size_t amountPosition = fakeMessage.find("100"); // where is the amount 
  fakeMessage.replace(amountPosition, 3, "200"); // position, amount of chars and the value

  const size_t commentPosition = fakeMessage.find("</body>"); // the invisible comment goes in front of the body   
  const std::string fakeStart = fakeMessage.substr(0, commentPosition); // everything before the comment
  const std::string fakeEnd = fakeMessage.substr(commentPosition); // everything after the comment

  // brute force attempt until a collison happens.   
  size_t counter = 0; // counter, which also acts as the edit in the comment
  while(true){

    const std::string fakeMessageWithComment = fakeStart + "<!-- " + std::to_string(counter) + " -->" + fakeEnd; // comment is invisible in the browser, but changes the hash

    unsigned char fakeHash[crypto_hash_sha256_BYTES]; // full hash of this try 
    crypto_hash_sha256(fakeHash, reinterpret_cast<const unsigned char*>(fakeMessageWithComment.c_str()), fakeMessageWithComment.size());

    char firstFourHexDigitsOfFakeHash[5]; 
    sodium_bin2hex(firstFourHexDigitsOfFakeHash, sizeof firstFourHexDigitsOfFakeHash, fakeHash, 2); 

    if(strcmp(firstFourHexDigitsOfFakeHash, firstFourHexDigitsOfOriginalHash) == 0){ // strcmp cause with == on char[] compares per adress not per adress
      std::cout << "Fake hash (first 4 hex digits):" << firstFourHexDigitsOfFakeHash << std::endl;
      std::cout << "Tries: " << counter << std::endl;
      std::cout << "Fake document: " << std::endl;
      std::cout << fakeMessageWithComment << std::endl;
      
      std::ofstream outputFile("fake.html");
      outputFile << fakeMessageWithComment;

      return 0;
    }
    counter++;
  }  

  return 0;
}
