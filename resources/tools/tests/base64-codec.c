// uses: Base64.c
//
// Byte-oriented Base64 encoding and decoding helpers.

#include "unit_test.h"
#include "Base64.h"

int wmain(void)
{
  char encoded[512];
  unsigned char decoded[256];
  unsigned char binary[300];
  unsigned char roundtrip[300];
  size_t length = 0;
  size_t encodedLength;
  const unsigned char raw[] = { 0x00, 0xFF, 0x80 };
  size_t i;

  encodedLength = Base64_Encode((const unsigned char *)"Hello, World!",13,
                                encoded,sizeof(encoded));
  Check(encodedLength == 20 &&
        memcmp(encoded,"SGVsbG8sIFdvcmxkIQ==",20) == 0,
        L"encode a standard phrase");

  Check(Base64_Encode((const unsigned char *)"f",1,encoded,sizeof(encoded)) == 4 &&
        memcmp(encoded,"Zg==",4) == 0,
        L"encode one byte with two padding characters");
  Check(Base64_Encode((const unsigned char *)"fo",2,encoded,sizeof(encoded)) == 4 &&
        memcmp(encoded,"Zm8=",4) == 0,
        L"encode two bytes with one padding character");
  Check(Base64_Encode((const unsigned char *)"foo",3,encoded,sizeof(encoded)) == 4 &&
        memcmp(encoded,"Zm9v",4) == 0,
        L"encode three bytes without padding");
  Check(Base64_Encode((const unsigned char *)"",0,encoded,sizeof(encoded)) == 0,
        L"empty input encodes to zero bytes");
  Check(Base64_Encode((const unsigned char *)"f",1,encoded,3) == 0,
        L"encoder rejects a short destination");
  Check(Base64_Encode(raw,3,encoded,sizeof(encoded)) == 4 &&
        memcmp(encoded,"AP+A",4) == 0,
        L"encoder works on arbitrary binary bytes");

  Check(Base64_Decode("SGVsbG8sIFdvcmxkIQ==",20,decoded,sizeof(decoded),
                      &length) == 1 &&
        length == 13 && memcmp(decoded,"Hello, World!",13) == 0,
        L"decode a standard phrase");

  Check(Base64_Decode("Zg==",4,decoded,sizeof(decoded),&length) == 1 &&
        length == 1 && decoded[0] == 'f',
        L"decode one byte with padding");

  Check(Base64_Decode("SGVsbG8s\n IFdvcmxk\tIQ==",23,decoded,sizeof(decoded),
                      &length) == 1 &&
        length == 13 && memcmp(decoded,"Hello, World!",13) == 0,
        L"decoder ignores whitespace");

  Check(Base64_Decode("SGVsbG8sIFdvcmxkIQ",18,decoded,sizeof(decoded),
                      &length) == 1 &&
        length == 13 && memcmp(decoded,"Hello, World!",13) == 0,
        L"decoder accepts missing padding");

  Check(Base64_Decode("AP-A",4,decoded,sizeof(decoded),&length) == 1 &&
        length == 3 && memcmp(decoded,raw,3) == 0,
        L"decoder accepts the URL-safe alphabet");
  Check(Base64_Decode("__8",3,decoded,sizeof(decoded),&length) == 1 &&
        length == 2 && decoded[0] == 0xFF && decoded[1] == 0xFF,
        L"decoder accepts the underscore URL-safe character");

  Check(Base64_Decode("AA==",4,decoded,sizeof(decoded),&length) == 1 &&
        length == 1 && decoded[0] == 0,
        L"decoder produces embedded NUL bytes");
  Check(Base64_Decode("",0,decoded,sizeof(decoded),&length) == 1 &&
        length == 0,
        L"empty input decodes to zero bytes");
  Check(Base64_Decode("   \r\n",5,decoded,sizeof(decoded),&length) == 1 &&
        length == 0,
        L"whitespace-only input decodes to zero bytes");

  Check(Base64_Decode("A",1,decoded,sizeof(decoded),&length) == 0,
        L"decoder rejects a lone symbol");
  Check(Base64_Decode("!!!!",4,decoded,sizeof(decoded),&length) == 0,
        L"decoder rejects invalid characters");
  Check(Base64_Decode("Zg=a",4,decoded,sizeof(decoded),&length) == 0,
        L"decoder rejects data after padding");
  Check(Base64_Decode("Zg===",5,decoded,sizeof(decoded),&length) == 0,
        L"decoder rejects too much padding");
  Check(Base64_Decode("Zg==",4,decoded,1,&length) == 1 && length == 1,
        L"decoder accepts an exact destination capacity");
  Check(Base64_Decode("Zm9v",4,decoded,2,&length) == 0,
        L"decoder rejects a short destination");
  Check(Base64_Decode("Zm9v",4,decoded,sizeof(decoded),NULL) == 0,
        L"decoder rejects a missing output length pointer");

  for (i = 0; i < sizeof(binary); i++)
    binary[i] = (unsigned char)(i * 37 + 11);
  encodedLength = Base64_Encode(binary,sizeof(binary),encoded,sizeof(encoded));
  Check(encodedLength == Base64_EncodeSize(sizeof(binary)),
        L"encoded size matches the helper");
  Check(Base64_Decode(encoded,encodedLength,roundtrip,sizeof(roundtrip),
                      &length) == 1 &&
        length == sizeof(binary) && memcmp(roundtrip,binary,sizeof(binary)) == 0,
        L"round trip preserves arbitrary bytes");

  return UnitFinish();
}
