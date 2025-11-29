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

#include "txt2cfg_offline.h"

#define INLINE __inline
#define INIT_RBUF_SIZE (256*1024) //initial size of buffer for rule[] 
#define RBUF_SCALEUP_FACTOR (1.5) //scalingup factor for buffer of rule[].
#define INIT_PRIMES_INDEX 13 //initial index of primes[].
#define HASH_LOAD_FACTOR (1.0) //load factor of hash entry.
//#define hash_val(P_IDX, A, B) ((((A)<<16)|(B))%primes[(P_IDX)])
#define hash_val(P_IDX, A, B) (((A)*(B+1))%primes[(P_IDX)])

static DICT *createDictionary  ();
static void rehash             (DICT *d);
static void scaleupRbuf        (DICT *d);
static CODE addRule2Dictionary (DICT *d, CODE left, CODE right);
static CODE searchRule         (DICT *d, CODE left, CODE right);
static CODE *preReading        (FILE *input, uint size_w);
static bool isMinimal          (CODE *w, int i);
static bool isMaximal          (CODE *w, int i);
static bool isRepetition       (CODE *w, int i);
static bool isPair             (CODE *w, int i);
static uint computeLCAd        (CODE i, CODE j);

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
bool isPair(CODE *w, int src) {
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

static INLINE
void scaleupRbuf(DICT *d)
{
  d->rbuf_size *= RBUF_SCALEUP_FACTOR;
  d->rule = (RULE*)realloc(d->rule, d->rbuf_size*sizeof(RULE));
  if (d->rule == NULL) {
    puts("Memory reallocate error (rule) at scaleupRbuf.");
    exit(1);
  }
  d->h_list = (CODE*)realloc(d->h_list, d->rbuf_size*sizeof(CODE));
  if (d->h_list == NULL) {
    puts("Memory reallocate error (h_list) at scaleupRbuf.");
    exit(1);
  }
}

static INLINE
void rehash(DICT *d)
{
  uint i;
  uint h;
  CODE temp;
  d->p_idx++;
  if (primes[d->p_idx] == 0) {
    puts("size of hash table is overflow");
    exit(1);
  }
  d->h_entry = (CODE*)realloc(d->h_entry, primes[d->p_idx]*sizeof(CODE));
  if (d->h_entry == NULL) {
    puts("Memory allocate error (h_entry) at rehash.");
    exit(1);
  }
  for (i = 0; i < primes[d->p_idx]; i++) {
    d->h_entry[i] = DUMMY_CODE;
  }
  for (i = CHAR_SIZE+1; i < d->num_rules; i++) {
    d->h_list[i] = DUMMY_CODE;
  }
  for (i = CHAR_SIZE+1; i < d->num_rules; i++) {
    h = hash_val(d->p_idx, d->rule[i].left, d->rule[i].right);
    temp = d->h_entry[h];
    d->h_entry[h] = (CODE)i;
    if (temp != DUMMY_CODE) {
      d->h_list[i] = temp;
    }
    else {
      d->h_list[i] = DUMMY_CODE;
    }
  } 
}

static INLINE
CODE addRule2Dictionary(DICT *d, CODE left, CODE right)
{
  CODE new_key = d->num_rules++;
  CODE temp;
  uint h;
  uint i;
  
  if (d->num_rules > d->rbuf_size) {
    scaleupRbuf(d);
  }

  if (d->num_rules > (uint)(primes[d->p_idx]*HASH_LOAD_FACTOR)) {
    rehash(d);
  }
  
  d->rule[new_key].left  = left;
  d->rule[new_key].right = right;

  if (new_key > DUMMY_CODE) {
    h = hash_val(d->p_idx, left, right);
    temp = d->h_entry[h];
    d->h_entry[h] = new_key;
    if (temp != DUMMY_CODE) {
      d->h_list[new_key] = temp;
    }
    else {
      d->h_list[new_key] = DUMMY_CODE;
    }
  }
  return new_key;
}

static INLINE
CODE searchRule(DICT *d, CODE left, CODE right)
{
  CODE key;
  uint h;

  h = hash_val(d->p_idx, left, right);
  key = d->h_entry[h];
  while (key != DUMMY_CODE) {
    if (d->rule[key].left == left && 
	d->rule[key].right == right) {
      return key;
    } else {
      key = d->h_list[key];
    }
  }
  return DUMMY_CODE;
}

static
DICT *createDictionary()
{
  uint i;
  DICT *d;

  d = (DICT*)malloc(sizeof(DICT));
  d->rbuf_size = INIT_RBUF_SIZE;
  d->p_idx = INIT_PRIMES_INDEX;

  d->rule = (RULE*)malloc(d->rbuf_size*sizeof(RULE));
  if (d->rule == NULL) {
    puts("Memory allocate error (rule) at createDictionary.");
    exit(1);
  }

  d->h_entry = (CODE*)malloc(primes[d->p_idx]*sizeof(CODE));
  if (d->h_entry == NULL) {
    puts("Memory allocate error (h_entry) at createDictionary.");
    exit(1);
  }
  for (i = 0; i < primes[d->p_idx]; i++) {
    d->h_entry[i] = DUMMY_CODE;
  }

  d->h_list = (CODE*)malloc(d->rbuf_size*sizeof(CODE));
  if (d->h_list == NULL) {
    puts("Memory allocate error (h_list) at InitDictionary.");
    exit(1);
  }
  for (i = 0; i < d->rbuf_size; i++) {
    d->h_list[i] = DUMMY_CODE;
  }

  for (i = 0; i < CHAR_SIZE; i++) {
    addRule2Dictionary(d, i, DUMMY_CODE);
  }
  addRule2Dictionary(d, DUMMY_CODE, DUMMY_CODE);

  return d;
}

static
CODE *preReading(FILE *input, uint size_w)
{
  CODE c;
  CODE *w;
  uint i;

  w = (CODE *)malloc(size_w*sizeof(CODE)+2);
  if (w == NULL) {
    puts("Memory allocate error at preReading.");
    exit(1);
  }
  w++;
  w[-1] = DUMMY_CODE;

  i = 0;
  while((c=getc(input)) != EOF) {
    w[i++] = c;
  }
  w[i] = DUMMY_CODE;
  printf("Size of w at the pre_reading: %d\n", size_w);

  return w;
}

void OutputGeneratedCFG(DICT *d, FILE *output)
{
  printf("Total production rules = %d\n", d->num_rules);
  fwrite(&d->txt_len,   sizeof(uint), 1, output);
  fwrite(&d->num_rules, sizeof(uint), 1, output);
  fwrite(d->rule+CHAR_SIZE+1, sizeof(RULE), d->num_rules-(CHAR_SIZE+1), output);
}

void DestructDict(DICT *d)
{
  if (d == NULL) return;
  if (d->rule    != NULL) free(d->rule);
  if (d->h_entry != NULL) free(d->h_entry);
  if (d->h_list  != NULL) free(d->h_list);
  free(d);
}

DICT *GrammarTrans_LCA(FILE *input)
{
  uint size_w = 0;
  int  src, dst;
  CODE new;
  CODE *w;
  DICT *d;
  uint num_loop = 0;
  
  fseek(input,0,SEEK_END);
  size_w = ftell(input);
  rewind(input);

  // preprocessing
  w = preReading(input, size_w);
  d = createDictionary();
  d->txt_len = size_w;

  while (1) {
    num_loop++;
    printf("\r");
    printf("[ %2d ] : |w| = [ %12d ] : |D| = [ %10d ]", 
	   num_loop, size_w, d->num_rules);
    fflush(stdout);
    for (src = dst = 0; src < size_w - 2; dst++) {
      if (isPair(w, src) == true) { // Is w[i,i+1] a replaced pair?
        // replace w[i, i+1] to "new".
        if ((new = searchRule(d, w[src], w[src+1])) == DUMMY_CODE) {
          new = addRule2Dictionary(d, w[src], w[src+1]);
        }
        w[dst] = new;
        src += 2;
      } else {
        // replace w[i+1, i+2] to "new".
        if ((new = searchRule(d, w[src+1], w[src+2])) == DUMMY_CODE) {
          new = addRule2Dictionary(d, w[src+1], w[src+2]);
        }
        w[dst] = w[src];
        dst++;
        w[dst] = new;
        src += 3;
      }
    }
    if (src == (size_w - 2)) {
      if ((new = searchRule(d, w[src], w[src+1])) == DUMMY_CODE) {
        new = addRule2Dictionary(d, w[src], w[src+1]);
      }
      w[dst] = new;
      dst++;
    } else if (src == (size_w - 1)) {
      w[dst] = w[src];
      dst++;
    }
    size_w = dst;
    if (size_w == 1) {
      printf("\n");
      break;
    }
  }
  w--;
  free(w);
  return d;
}
