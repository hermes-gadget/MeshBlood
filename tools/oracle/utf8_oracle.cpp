
#include <cstdio>
#include <cstring>
#include "helpers/UTF8Helpers.h"
int main() {
  const char* name = "Example RPT \xF0\x9F\x94\x8B\xF0\x9F\x87\xB5\xF0\x9F\x87\xB1";
  printf("len=%zu p24=%zu p23=%zu\n", strlen(name), mesh::validUtf8PrefixLength(name,24), mesh::validUtf8PrefixLength(name,23));
  const char overlong[] = {'A', (char)0xC0, (char)0xAF, 0};
  const char surrogate[] = {'A', (char)0xED, (char)0xA0, (char)0x80, 0};
  const char oor[] = {'A', (char)0xF4, (char)0x90, (char)0x80, (char)0x80, 0};
  const char trunc[] = {'A', (char)0xF0, (char)0x9F, 0};
  const char cont[] = {'A', (char)0x80, 'B', 0};
  printf("%zu %zu %zu %zu %zu\n", mesh::validUtf8PrefixLength(overlong,sizeof overlong), mesh::validUtf8PrefixLength(surrogate,sizeof surrogate), mesh::validUtf8PrefixLength(oor,sizeof oor), mesh::validUtf8PrefixLength(trunc,sizeof trunc), mesh::validUtf8PrefixLength(cont,sizeof cont));
  printf("pad_ok=%d pad_zeros=%d pad_ext=%d pad_2ext=%d pad_ctrl=%d pad_surrogate=%d\n",
    (int)mesh::isValidUtf8TextAndPadding((const uint8_t*)"abc",3),
    (int)mesh::isValidUtf8TextAndPadding((const uint8_t*)"abc\0\0",5),
    (int)mesh::isValidUtf8TextAndPadding((const uint8_t[]){'a',0,7,0},4),
    (int)mesh::isValidUtf8TextAndPadding((const uint8_t[]){'a',0,7,7},4),
    (int)mesh::isValidUtf8TextAndPadding((const uint8_t[]){'a',1,'b'},3),
    (int)mesh::isValidUtf8TextAndPadding((const uint8_t[]){'A',0xED,0xA0,0x80},4));
  return 0;
}
