/* 
 *  Copyright (c) 2011-2012 Shirou Maruyama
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

#include"enc2txt.h"

#define INLINE __inline
#define OUTPUT_BUFF_SIZE 32768

static char wbuffer[OUTPUT_BUFF_SIZE];
static uint buf_pos = 0;

static uint bits(uint n);
static void expandLeaf(RULE *rule, CODE code, FILE *output);
static void expandLeafToBuffer(RULE *rule, CODE code, unsigned char *output, size_t outsize, size_t *pos, int *ok);

static INLINE
uint bits (uint n)
{ 
  uint b = 0;
  while (n)
    { b++; n >>= 1; }
  return b;
}

static INLINE
void expandLeaf(RULE *rule, CODE leaf, FILE *output) {
  if (leaf < CHAR_SIZE) {
    wbuffer[buf_pos++] = (char)leaf;
    if (buf_pos == OUTPUT_BUFF_SIZE) {
      fwrite(wbuffer, 1, OUTPUT_BUFF_SIZE, output);
      buf_pos = 0;
    }
  }
  else {
    expandLeaf(rule, rule[leaf].left,  output);
    expandLeaf(rule, rule[leaf].right, output); 
  }
}

void DecodeCFG(FILE *input, FILE *output) {
  uint i;
  RULE *rule;
  uint num_rules, txt_len;
  BITIN *bitin;
  uint exc, sp;
  uint stack[256];
  CODE newcode, leaf;
  uint bit_len;
  uchar paren;

  buf_pos = 0;
  fread(&txt_len,   sizeof(uint), 1, input);
  fread(&num_rules, sizeof(uint), 1, input);
  rule = (RULE*)malloc(sizeof(RULE)*num_rules);
  for (i = 0; i <= CHAR_SIZE; i++) {
    rule[i].left  = (CODE)i;
    rule[i].right = DUMMY_CODE;
  }

  for (i = CHAR_SIZE+1; i < num_rules; i++) {
    rule[i].left  = DUMMY_CODE;
    rule[i].right = DUMMY_CODE;
  }

  bitin = createBitin(input);
  newcode = CHAR_SIZE;
  exc = 0; sp = 0;
  while (1) {
    paren = readBits(bitin, 1);
    if (paren == OP) {
      exc++;
      bit_len = bits(newcode);
      leaf = readBits(bitin, bit_len);
      expandLeaf(rule, leaf, output);
      stack[sp++] = leaf;
    }
    else {
      if (--exc == 0) break;
      newcode++;
      rule[newcode].right = stack[--sp];
      rule[newcode].left  = stack[--sp];
      stack[sp++] = newcode;
    }
  }
  fwrite(wbuffer, 1, buf_pos, output);
  free(bitin->buftop);
  free(bitin);
  free(rule);
}

size_t DecodeCFGToBuffer(const unsigned char *input, size_t insize, unsigned char *output, size_t outsize) {
  uint i;
  RULE *rule;
  uint num_rules, txt_len;
  BITIN *bitin;
  uint exc, sp;
  uint stack[256];
  CODE newcode, leaf;
  uint bit_len;
  uchar paren;
  size_t pos = 0;
  size_t offset;
  int ok = 1;

  if (insize < 2 * sizeof(uint)) {
    return 0;
  }

  memcpy(&txt_len, input, sizeof(uint));
  memcpy(&num_rules, input + sizeof(uint), sizeof(uint));
  offset = sizeof(uint) * 2;

  if (num_rules <= CHAR_SIZE) {
    return 0;
  }

  rule = (RULE*)malloc(sizeof(RULE) * num_rules);
  if (rule == NULL) {
    return 0;
  }

  for (i = 0; i <= CHAR_SIZE; i++) {
    rule[i].left  = (CODE)i;
    rule[i].right = DUMMY_CODE;
  }

  for (i = CHAR_SIZE + 1; i < num_rules; i++) {
    rule[i].left = DUMMY_CODE;
    rule[i].right = DUMMY_CODE;
  }

  if (offset > insize) {
    free(rule);
    return 0;
  }

  bitin = createBitinFromMemory(input + offset, insize - offset);
  newcode = CHAR_SIZE;
  exc = 0; sp = 0;
  while (ok) {
    paren = readBits(bitin, 1);
    if (paren == OP) {
      exc++;
      bit_len = bits(newcode);
      leaf = readBits(bitin, bit_len);
      expandLeafToBuffer(rule, leaf, output, outsize, &pos, &ok);
      if (!ok) break;
      stack[sp++] = leaf;
    }
    else {
      if (--exc == 0) break;
      newcode++;
      if (newcode >= num_rules || sp < 2) { ok = 0; break; }
      rule[newcode].right = stack[--sp];
      rule[newcode].left  = stack[--sp];
      stack[sp++] = newcode;
    }
  }

  free(bitin->buftop);
  free(bitin);
  free(rule);

  if (!ok || pos != txt_len) {
    return 0;
  }
  return pos;
}

static INLINE
void expandLeafToBuffer(RULE *rule, CODE leaf, unsigned char *output, size_t outsize, size_t *pos, int *ok) {
  if (!*ok) return;
  if (leaf < CHAR_SIZE) {
    if (*pos >= outsize) {
      *ok = 0;
      return;
    }
    output[*pos] = (unsigned char)leaf;
    (*pos)++;
  }
  else {
    expandLeafToBuffer(rule, rule[leaf].left,  output, outsize, pos, ok);
    expandLeafToBuffer(rule, rule[leaf].right, output, outsize, pos, ok);
  }
}
