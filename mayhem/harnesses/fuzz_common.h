// Shared helpers for the mxml libFuzzer harnesses (mayhem/harnesses/).
#ifndef FUZZ_COMMON_H
#define FUZZ_COMMON_H
#include "mxml.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// mxmlLoadString() takes a NUL-terminated C string (mxml.h contract), so copy
// the fuzz data and terminate it.
static char *fuzz_cstr(const uint8_t *data, size_t size)
{
  char *s = (char *)malloc(size + 1);
  if (!s)
    return NULL;
  if (size)
    memcpy(s, data, size);
  s[size] = '\0';
  return s;
}

// Discard parse errors instead of printing every bad input to stderr.
static void fuzz_error_cb(void *cbdata, const char *message)
{
  (void)cbdata;
  (void)message;
}

// Delete the whole tree a load returned (climb to the top-most ancestor).
static void fuzz_delete_tree(mxml_node_t *node)
{
  mxml_node_t *parent;
  if (!node)
    return;
  while ((parent = mxmlGetParent(node)) != NULL)
    node = parent;
  mxmlDelete(node);
}
#endif
