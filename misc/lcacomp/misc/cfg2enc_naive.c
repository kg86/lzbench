/* 
 *  Copyright (c) 2011 Shirou Maruyama
 * 
 *   Redistribution and use in source and binary forms, with or without
 *   modification, are permitted provided that the following conditions
 *   are met:
 * 
 *   1. Redistributions of source code must retain the above Copyright
 *      notice, this list of conditions and the following disclaimer.
 *
 *   2. Redistributions in binary form must reproduce the above Copyright
 *      notice, this list of conditions and the following disclaimer in the
 *      documentation and/or other materials provided with the distribution.
 *
 *   3. Neither the name of the authors nor the names of its contributors
 *      may be used to endorse or promote products derived from this
 *      software without specific prior written permission.
 */

//post-order encoding of CFGs
//implemented by maruyama

#include "cfg2enc_naive.h"

#define INLINE __inline

static INLINE
uint bits (uint n)
{ uint b = 0;
  while (n)
    { b++; n >>= 1; }
  return b;
}

void EncodeCFG_Naive(EDICT *dict, FILE *output) {
  uint i;
  BITOUT *bitout = createBitout(output);
  uint bitlen = bits(dict->numRules-1);
  printf("Encoding CFG ... ");
  fflush(stdout);
  fwrite(&(dict->txtlen), sizeof(uint), 1, output);
  fwrite(&(dict->numRules), sizeof(uint), 1, output);
  for (i = CHAR_SIZE+1; i < dict->numRules; i++) {
    writeBits(bitout, dict->rule[i].left, bitlen);
    writeBits(bitout, dict->rule[i].right, bitlen);
  }
  flushBitout(bitout);
  printf("Done!\n");
}

EDICT *ReadCFG(FILE *input) {
  uint i;
  uint numRules, txtlen;
  EDICT *dict;
  RULE *rule;
  CODE *tcode;

  fread(&txtlen, sizeof(uint), 1, input);
  fread(&numRules, sizeof(uint), 1, input);

  rule = (RULE*)malloc(sizeof(RULE) * (numRules));
  printf("numRules = %d\n", numRules);

  for (i = 0; i <= CHAR_SIZE; i++) {
    rule[i].left = (CODE)i;
    rule[i].right = DUMMY_CODE;
  }

  fread(rule+CHAR_SIZE+1, sizeof(RULE), numRules-(CHAR_SIZE+1), input);

  dict = (EDICT*)malloc(sizeof(EDICT));
  dict->txtlen = txtlen;
  dict->numRules = numRules;
  dict->start = numRules-1;
  dict->rule = rule;
  return dict;
}

void DestructEDict(EDICT *dict)
{
  free(dict->rule);
  free(dict);
}


#ifdef TXT2ENC_NAIVE
int main(int argc, char *argv[])
{
  FILE *input, *output;
  EDICT *dict;

  if (argc != 3) {
    printf("usage: %s target_cfg_file output_enc_file\n", argv[0]);
    exit(1);
  }
  input = fopen(argv[1], "rb");
  output = fopen(argv[2], "wb");
  if (input == NULL || output == NULL) {
    printf("File open error.\n");
    exit(1);
  }
  dict = ReadCFG(input);
  EncodeCFG_Naive(dict, output);
  DestructEDict(dict);
  fclose(input); fclose(output);
  exit(0);
}
#endif
