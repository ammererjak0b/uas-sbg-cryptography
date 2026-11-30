#include <iostream>
#include <gmpxx.h>
#include <sodium.h>
#include "dbghelp.h"
#include "certhelp.h"

/*
  AUTHOR: Jakob Ammerer
  TODO: client proves he owns the private key without sending it
  SOURCES: 
    - [0]: Lecture slides Hybrid_Encryption_Further_topics.pdf, slides 8-10 (challenge-response)
  AI-USAGE Claude Sonnet 5.5
    -[AI-0]: Console Output (Usage statements) & the else with all the options
    -[AI-1]: Discussion about mpz_class overload for the equals (==) operator on how you would implement that in c++ by yourself in a class.
    -[AI-2]: If-Else structure
    -[AI-3]: Preparation of the arguments i used for my test runs.     
  -Notes: 
*/

// reused from LBS01.cpp (Signature Lab)
template <size_t N> // N = array size in byte
void libsodium_to_GMP(const unsigned char (&libsodium_value)[N], mpz_class &GMP_value);
mpz_class hashToGMP(const char * const message, size_t messageLenght);

bool serverReadPublicKey(const std::string &crtFile);
bool clientReadPrivateKey(const std::string &pemFile);
bool serverCreateChallenge(const std::string &crtFile);
bool clientCreateResponse(const std::string &challengeString, const std::string &pemFile);
bool serverVerifyResponse(const std::string &responseString, const std::string &randomString);


int main(const int argc, const char * const argv [])
{
  if (sodium_init() == -1){
    return 1;
  }

  // [AI-0]
  if(argc < 3){
    std::cerr << "Usage: " << argv[0] << " <operation> <operand 1> [<operand 2>]" << std::endl;
    std::cerr << "  ServerReadPublicKey <cert.crt>" << std::endl;
    std::cerr << "  ClientReadPrivateKey <key.pem>" << std::endl;
    std::cerr << "  ServerCreateChallenge <cert.crt>" << std::endl;
    std::cerr << "  ClientCreateResponse <c> <key.pem>" << std::endl;
    std::cerr << "  ServerVerifyResponse <h> <r>" << std::endl;
    return 2;
  }

  const std::string method = argv[1];

  // [AI-2]
  if (method == "ServerReadPublicKey" && argc == 3)
  {    
    std::string crtFile = argv[2];
    return serverReadPublicKey(crtFile);
  }
  else if (method == "ClientReadPrivateKey" && argc == 3)
  {
    std::string pemFile = argv[2];
    return clientReadPrivateKey(pemFile);
  }
  else if (method == "ServerCreateChallenge" && argc == 3)
  {
    std::string crtFile = argv[2];
    return serverCreateChallenge(crtFile);
  }
  else if (method == "ClientCreateResponse" && argc == 4)
  {
    std::string challengeAsString = argv[2]; // c
    std::string pemFile = argv[3];
    return clientCreateResponse(challengeAsString, pemFile);
  }
  else if (method == "ServerVerifyResponse" && argc == 4)
  {
    std::string responseAsString = argv[2];
    std::string randomAsString = argv[3];
    return serverVerifyResponse(responseAsString, randomAsString);
  }
  else{
    // [AI-0]
    std::cerr << "Usage: " << argv[0] << " <operation> <operand 1> [<operand 2>]" << std::endl;
    std::cerr << "  ServerReadPublicKey <cert.crt>" << std::endl;
    std::cerr << "  ClientReadPrivateKey <key.pem>" << std::endl;
    std::cerr << "  ServerCreateChallenge <cert.crt>" << std::endl;
    std::cerr << "  ClientCreateResponse <c> <key.pem>" << std::endl;
    std::cerr << "  ServerVerifyResponse <h> <r>" << std::endl;
    return 2;
  }

  return 0;
}

template <size_t N> // N = array size in byte

void libsodium_to_GMP(const unsigned char (&libsodium_value)[N], mpz_class &GMP_value)
{
  GMP_value = 0;
  for (const auto &libsodium_byte : libsodium_value)
  {
    GMP_value *= 256;
    GMP_value += libsodium_byte;
  }
}

mpz_class hashToGMP(const char * const message, size_t messageLenght){
  // hash message with sha512
  unsigned char hash[crypto_hash_sha512_BYTES];
  crypto_hash_sha512(hash, reinterpret_cast<const unsigned char*>(message), messageLenght);

  mpz_class hashValueGMP;
  libsodium_to_GMP(hash, hashValueGMP);

  return hashValueGMP;
}

/// öffentlicher Schlüssel (e, N) jeder darf den wissen
/// steht im Zertifikat: zeigt, wem er gehört
/// Server stellt damit das Secret
bool serverReadPublicKey(const std::string &crtFile){
  mpz_class e;
  mpz_class N;
  
  if (!ReadPublicKeyFromFile(crtFile.c_str(), e, N)){ 
    return false;
  }
  std::cout << "Successfully read certificate File." << std::endl;
  return true;
}

/// geheimer Key (d, N), nur der Client hat ihn
/// mit Passwort geschützt
/// nur damit lässt sich das Secret auflösen
bool clientReadPrivateKey(const std::string &pemFile){ // uses certhelp.cpp provided to us to easier handle the openssl api
  mpz_class d;
  mpz_class N;

  if(!ReadPrivateKeyFromFile(pemFile.c_str(), d, N)){
    return false;
  }
   std::cout << "Successfully read pem File." << std::endl;
  return true;
}

/// Server denkt sich eine Zufallszahl r aus (wenn r bekannt, kann man sie lösen => deshalb rotiert)
/// sperrt verschküsselt sie mit public Schlüssel: c = r^e mod N
/// jedes Mal neu => alte Antworten nützen also auch nichts mehr
/// [0]
bool serverCreateChallenge(const std::string &crtFile){
  mpz_class e;
  mpz_class N;
  
  if (!ReadPublicKeyFromFile(crtFile.c_str(), e, N)){
    return false; // certhelp prints the error
  }

  // random state from he01
  gmp_randstate_t prngState;
  gmp_randinit_default(prngState);
  gmp_randseed_ui(prngState, time(nullptr));

  mpz_class r;
  mpz_urandomm(r.get_mpz_t(), prngState, N.get_mpz_t());
  gmp_randclear(prngState); // free generator memory

  mpz_class c;
  mpz_powm(c.get_mpz_t(), r.get_mpz_t(), e.get_mpz_t(), N.get_mpz_t()); // c = r^e mod N

  std::cout << "Challenge: " << c << std::endl;
  std::cout << "Random number: " << r << std::endl;
  return true;
}

/// Client öffnet c mit dem Secre: r = c^d mod N
/// r wird aber nicht verschickt, sondern der Hash von r
/// so wird bewiesen, dass der client r kennt ohne r zu revealen.
bool clientCreateResponse(const std::string &challengeAsString, const std::string &pemFile){
  mpz_class d;
  mpz_class N;

  if (!ReadPrivateKeyFromFile(pemFile.c_str(), d, N)){ 
    return false;
  }

  const mpz_class c(challengeAsString); 

  mpz_class r;
  mpz_powm(r.get_mpz_t(), c.get_mpz_t(), d.get_mpz_t(), N.get_mpz_t()); // r = c^d mod N

  const std::string rAsString = r.get_str(); 
  const mpz_class h = hashToGMP(rAsString.c_str(), rAsString.length()); // SHA-512

  std::cout << h << std::endl;
  return true;
}

/// Server macht selbst den Hash von r
/// wenn er gleich ist, weiß der Server das Client den richtigen Key hat
/// wenn ungleich, wird abgelehnt
bool serverVerifyResponse(const std::string &responseAsString, const std::string &randomAsString){
  const mpz_class response(responseAsString); // h from client
  const mpz_class expected = hashToGMP(randomAsString.c_str(), randomAsString.length()); 

  // [AI-1]: 
  if (response == expected){
    std::cout << "Authenticated successfully" << std::endl;
  }
  else{
    std::cout << "Authentication failed" << std::endl;
  }
  return true;
}

