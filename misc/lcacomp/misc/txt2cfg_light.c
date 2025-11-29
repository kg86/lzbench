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


//lightweight, offline, linear time algorithm LCA (using disk space)
//Implemented by maruyama

#include "txt2cfg_light.h"

#define INLINE __inline
#define BUFF_SIZE (32*1024)

static bool isRepetition(CODE *w, int i);
static bool isMinimal(CODE *w, int i);
static uint computeLCAd(CODE i, CODE j);
static bool isMaximal(CODE *w, int i);
static bool isPair(CODE *w, int i);
static void outputDictionaryTmp(DICT *dict, FILE *output);
static void outputDictionary(uint txtlen, uint numRules, 
			     FILE *input, FILE *output);
static DICT *createDictionary();
static void initDictionary(DICT *dict);
static CODE searchRule(DICT *dict, CODE left, CODE right);
static CODE addRule2Dictionary(DICT *dict, CODE left, CODE right);
static CODE *initSeq(FILE *input, FILE *seq, uint *size_w);
static void destructDict(DICT *dict);

static
CODE *initSeq(FILE *input, FILE *seq, uint *size_w)
{
  uchar *c;
  uint i;
  uint rd;
  CODE *w;

  w = (CODE *)malloc(sizeof(CODE)*(BUFF_SIZE+2));
  c = (uchar*)malloc(sizeof(uchar)*(BUFF_SIZE));
  if (w == NULL || c == NULL) {
    puts("Memory allocate error at initSeq");
    exit(1);
  }
  w++;
  w[-1] = DUMMY_CODE;
  w[BUFF_SIZE] = DUMMY_CODE;

  while((rd = fread(c, sizeof(char), BUFF_SIZE, input)) != 0) {
    for (i = 0; i < rd; i++) {
      w[i] = (CODE)c[i];
    }
    fwrite(w, sizeof(CODE), rd, seq);
    *size_w += i;
  }
  printf("Size of w : %d\n", *size_w);
  free(c);

  return w;
}

static INLINE
bool isRepetition(CODE *w, int src)
{
  if (w[src] != w[src+1]) {
    return false;
  }
  return true;
}

static INLINE
bool isMinimal(CODE *w, int i)
{
  if ((w[i-1] > w[i]) && (w[i] < w[i+1])) {
    return true;
  } else {
    return false;
  }
}

static INLINE
uint computeLCAd(CODE i, CODE j)
{
  uint Ni, Nj;
  uint x;
  Ni = 2*i - 1;
  Nj = 2*j - 1;
  x = Ni ^ Nj;
  x = (uint)floor(LOG2(x));
  return x;
}

static INLINE
bool isMaximal(CODE *w, int i)
{
  if (!(w[i-1] < w[i] && w[i] < w[i+1] && w[i+1] < w[i+2]) &&
      !(w[i-1] > w[i] && w[i] > w[i+1] && w[i+1] > w[i+2]))
    {
      return false;
    }
  if (computeLCAd(w[i],w[i+1]) > computeLCAd(w[i-1],w[i]) &&
      computeLCAd(w[i],w[i+1]) > computeLCAd(w[i+1],w[i+2])) {
    return true;
  } else {
    return false;
  }
}

static INLINE
bool isPair(CODE *w, int src)
{
  //printf("w[%d] = %d\n", src, w[src]);
  fflush(stdout);
  if (isRepetition(w, src)) {
    return true;
  }
  else if (isRepetition(w, src+1)) {
    return false;
  }
  else if (isRepetition(w, src+2)) {
    return true;
  }
  else if (isMinimal(w, src) || isMaximal(w, src)) {
    return true;
  }
  else if (isMinimal(w, src+1) || isMaximal(w, src+1)) {
    return false;
  }
  return true;
}

static
void initDictionary(DICT *dict)
{
  uint i;
  dict->offset = dict->numRules - (CHAR_SIZE + 1);

  for (i = CHAR_SIZE+1; i < dict->buffsize; i++) {
    dict->rule[i].left = DUMMY_CODE;
    dict->rule[i].right = DUMMY_CODE;
  }
  for (i = 0; i < primes[dict->hashnum]; i++) {
    dict->first[i] = DUMMY_CODE;
  }
  for (i = CHAR_SIZE+1; i < dict->buffsize; i++) {
    dict->next[i] = DUMMY_CODE;
  }
}

static INLINE
CODE searchRule(DICT *dict, CODE left, CODE right)
{
  RULE *rule = dict->rule;
  CODE *first = dict->first;
  CODE *next = dict->next;
  uint offset = dict->offset;
  uint hashnum = dict->hashnum;
  CODE key;
  uint h;

  h = ((left * (uint)right) % primes[hashnum]);
  key = first[h];
  while (key != DUMMY_CODE) {
    if (rule[key-offset].left == left && rule[key-offset].right == right) {
      return key;
    } else {
      key = next[key-offset];
    }
  }
  return DUMMY_CODE;
}

static INLINE
CODE addRule2Dictionary(DICT *dict, CODE left, CODE right)
{
  RULE *rule = dict->rule;
  CODE *first = dict->first;
  CODE *next = dict->next;
  CODE new_key = dict->numRules;
  uint offset = dict->offset;
  uint hashnum = dict->hashnum;
  CODE temp;
  uint h;
  uint i;
  
  dict->numRules++;
  if (dict->numRules - offset > dict->buffsize) {
    dict->buffsize *= DICTIONARY_SCALING_FACTOR;

    dict->rule = (RULE*)realloc(dict->rule, dict->buffsize*sizeof(RULE));
    if (dict->rule == NULL) {
      puts("Memory reallocate error (rule) at InitDictionary.");
      exit(1);
    }
    dict->next = (CODE*)realloc(dict->next, dict->buffsize*sizeof(CODE));
    if (dict->next == NULL) {
      puts("Memory reallocate error (next) at InitDictionary.");
      exit(1);
    }
    rule = dict->rule;
    next = dict->next;
  }

  if (dict->numRules - offset > (int)(primes[hashnum]*LOAD_FACTOR)) {
    hashnum++;
    if (primes[hashnum] == 0) {
      puts("hash function is overflow");
      exit(1);
    }
    first = (CODE*)realloc(first, primes[hashnum]*sizeof(CODE));
    if (first == NULL) {
      puts("Memory allocate error (first) at addRule2Dictionary.");
      exit(1);
    }
    for (i = 0; i < primes[hashnum]; i++) {
      first[i] = DUMMY_CODE;
    }
    for (i = CHAR_SIZE+1; i < dict->numRules - offset; i++) {
      next[i] = DUMMY_CODE;
    }
    for (i = CHAR_SIZE+1; i < dict->numRules - offset; i++) {
      h =((rule[i].left * (uint)rule[i].right) % primes[hashnum]);
      next[i] = DUMMY_CODE;
      temp = first[h];
      if (temp != DUMMY_CODE) {
	first[h] = i + offset;
	next[i] = temp;
      } else {
	first[h] = i + offset;
      }
    }
    dict->hashnum = hashnum;
    dict->first = first;
  }

  if (new_key > DUMMY_CODE) {
    rule[new_key-offset].left = left;
    rule[new_key-offset].right = right;
    h = ((left * (uint)right) % primes[hashnum]);
    next[new_key-offset] = DUMMY_CODE;
    temp = first[h];
    if (temp != DUMMY_CODE) {
      first[h] = new_key;
      next[new_key-offset] = temp;
    } else {
      first[h] = new_key;
    }
  }
  return new_key;
}

static
DICT *createDictionary()
{
  uint i;
  DICT *dict;

  dict = (DICT*)malloc(sizeof(DICT));
  dict->numRules = 0;
  dict->offset = 0;
  dict->buffsize = INIT_DICTIONARY_SIZE;
  dict->hashnum = INIT_HASH_NUM;

  dict->rule = (RULE*)malloc(dict->buffsize*sizeof(RULE));
  if (dict->rule == NULL) {
    puts("Memory allocate error (rule) at InitDictionary.");
    exit(1);
  }
  dict->first = (CODE*)malloc(primes[dict->hashnum]*sizeof(CODE));
  if (dict->first == NULL) {
    puts("Memory allocate error (first) at InitDictionary.");
    exit(1);
  }
  for (i = 0; i < primes[dict->hashnum]; i++) {
    dict->first[i] = DUMMY_CODE;
  }
  dict->next = (CODE*)malloc(dict->buffsize*sizeof(CODE));
  if (dict->next == NULL) {
    puts("Memory allocate error (next) at InitDictionary.");
    exit(1);
  }

  for (i = 0; i < CHAR_SIZE; i++) {
    addRule2Dictionary(dict, i, DUMMY_CODE);
  }
  addRule2Dictionary(dict, DUMMY_CODE, DUMMY_CODE);
  dict->offset = CHAR_SIZE + 1;

  return dict;
}

static
void outputDictionaryTmp(DICT *dict, FILE *output)
{
  int numRules = dict->numRules - (dict->offset + CHAR_SIZE + 1);
  RULE *rule = dict->rule + CHAR_SIZE + 1;
  fwrite(&numRules, sizeof(uint), 1, output);
  fwrite(rule, sizeof(RULE), numRules, output);
}

static
void outputDictionary(uint txtlen, uint numRules, FILE *input, FILE *output)
{
  uint i;
  uint num;
  uint cnt = CHAR_SIZE+1;
  RULE rule;

  fwrite(&txtlen, sizeof(uint), 1, output);
  fwrite(&numRules, sizeof(uint), 1, output);
  
  while (cnt < numRules) {
    fread(&num, sizeof(uint), 1, input);
    for (i=0; i < num; i++) {
      fread(&rule, sizeof(RULE), 1, input);
      fwrite(&rule, sizeof(RULE), 1, output);
    }
    cnt += num;
  }
}

static
void destructDict(DICT *dict)
{
  free(dict->rule);
  free(dict->first);
  free(dict->next);
  free(dict);
}

void GrammarTrans_LCA(FILE *input, FILE *output)
{
  uint size_w = 0;
  uint st, dt;
  uint slen, dlen;
  uint lg;
  CODE new;
  CODE *w;
  DICT *dict;
  uint numloop = 0;
  uint oft;
  FILE *seq1, *seq2;
  char seqname1[] = "./__seq1__.tmp";
  char seqname2[] = "./__seq2__.tmp";
  char *sn1, *sn2;
  char *sntmp;
  FILE *dictmp;
  char dictmpname[] = "./__dictmp__.tmp";

  dictmp = fopen(dictmpname, "wb");
  if (dictmp == NULL) {
    printf("dictmp file open error\n");
    exit(1);
  }

  sn1 = seqname1;
  sn2 = seqname2;
  seq1 = fopen(sn1, "wb");
  if (seq1 == NULL) {
    printf("tmp file open error\n");
    exit(1);
  }
  w = initSeq(input, seq1, &size_w);
  fclose(seq1);
  dict = createDictionary();
  dict->txtlen = size_w;

  while (1) {
    numloop++;
    printf("\r[ %2d ] : |w| = [ %12d ] : |D| = [ %10d ]", 
	   numloop, size_w, dict->numRules);
    fflush(stdout);
    seq1 = fopen(sn1, "rb");
    seq2 = fopen(sn2, "wb");
    if (seq1 == NULL || seq2 == NULL) {
      printf("tmp file open error\n");
    }
    w[-1] = DUMMY_CODE;
    oft = fread(w, sizeof(CODE), BUFF_SIZE, seq1);
    initDictionary(dict);
    slen = 0; dlen = 0;
    while ((int)slen < (int)size_w - 3) {
      lg = fread(w+oft, sizeof(CODE), BUFF_SIZE-oft, seq1);
      lg += oft;
      st = 0; dt = 0;
      while (st < lg - 3) {
	if (isPair(w, st) == true) {
	  if ((new = searchRule(dict, w[st], w[st+1])) == DUMMY_CODE) {
	    new = addRule2Dictionary(dict, w[st], w[st+1]);
	  }
	  w[dt++] = new;
	  st += 2;
	}
	else {
	  if ((new = searchRule(dict, w[st+1], w[st+2])) == DUMMY_CODE) {
	    new = addRule2Dictionary(dict, w[st+1], w[st+2]);
	  }
	  w[dt++] = w[st];
	  w[dt++] = new;
	  st += 3;
	}
      }
      fwrite(w, sizeof(CODE), dt, seq2);
      if (st == (lg - 3)) {
	oft = 3;
	w[-1] = w[lg-4];
	w[0]  = w[lg-3];
	w[1]  = w[lg-2];
	w[2]  = w[lg-1];
      }
      else if (st == (lg - 2)) {
	oft = 2;
	w[-1] = w[lg-3];
	w[0]  = w[lg-2];
	w[1]  = w[lg-1];
      }
      else if (st == (lg - 1)) {
	oft = 1;
	w[-1] = w[lg-2];
	w[0]  = w[lg-1];
      }
      else {
	puts("exception error at the compressing process1.");
	exit(1);
      }
      slen += st; dlen += dt;
    }
    if (slen == (size_w - 3)) {
      if ((new = searchRule(dict, w[0], w[1])) == DUMMY_CODE) {
	new = addRule2Dictionary(dict, w[0], w[1]);
      }
      fwrite(&new, sizeof(CODE), 1, seq2);
      fwrite(&(w[2]), sizeof(CODE), 1, seq2);
      dlen += 2;
    }
    else if (slen == (size_w - 2)) {
      if ((new = searchRule(dict, w[0], w[1])) == DUMMY_CODE) {
	new = addRule2Dictionary(dict, w[0], w[1]);
      }
      fwrite(&new, sizeof(CODE), 1, seq2);
      dlen++;
    }
    else if (slen == (size_w - 1)) {
      fwrite(&(w[0]), sizeof(CODE), 1, seq2);
      dlen++;
    }
    else {
      puts("exception error at the compressing process2.");
      exit(1);
    }
    size_w = dlen;
    fclose(seq1);
    fclose(seq2);
    outputDictionaryTmp(dict, dictmp);
    if (size_w == 1) {
      printf("\n");
      break;
    }
    sntmp = sn2;
    sn2 = sn1;
    sn1 = sntmp;
  }
  printf("Total production rules = %d\n", dict->numRules);
  remove(sn1);
  remove(sn2);
  w--;
  free(w);
  fclose(dictmp);

  dictmp = fopen(dictmpname, "rb");
  if (dictmp == NULL) {
    printf("dictmp file open error\n");
    exit(1);
  }

  outputDictionary(dict->txtlen, dict->numRules, dictmp, output);
  fclose(dictmp);
  remove(dictmpname);
  destructDict(dict);
}
