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


#ifndef TXT2CFG_OFFLINE_H
#define TXT2CFG_OFFLINE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "lcacommon.h"

typedef struct Dictionary {
  uint txt_len;
  RULE *rule;
  uint num_rules;
  CODE *h_entry;
  CODE *h_list;
  uint rbuf_size;
  uint p_idx;
} DICT;

// function prototype declarations
DICT *GrammarTrans_LCA  (FILE *input);
void OutputGeneratedCFG (DICT *dict, FILE *output);
void DestructDict       (DICT *dict);

#endif /* TXT2CFG_OFFLINE_H */
