// mxmlLoadIO() through a read callback that hands the document out in short
// chunks (byte 0 sets the chunk size), exercising the buffered reader across
// refills. Byte 1 enables a custom-data type with load/save callbacks and a
// user entity callback. The tree is written back with mxmlSaveIO().
#include "fuzz_common.h"

typedef struct
{
  const uint8_t *data;
  size_t size;
  size_t pos;
  size_t chunk;
} reader_t;

static size_t read_cb(void *cbdata, void *buffer, size_t bytes)
{
  reader_t *r = (reader_t *)cbdata;
  size_t n = r->size - r->pos;
  if (n > bytes)
    n = bytes;
  if (n > r->chunk)
    n = r->chunk;
  memcpy(buffer, r->data + r->pos, n);
  r->pos += n;
  return n;
}

static size_t write_cb(void *cbdata, void *buffer, size_t bytes)
{
  (void)cbdata;
  (void)buffer;
  return bytes;
}

static void cust_free(void *cbdata, void *custdata)
{
  (void)cbdata;
  free(custdata);
}

static bool cust_load(void *cbdata, mxml_node_t *node, const char *s)
{
  (void)cbdata;
  if (s[0] == '!')
    return false;  // reject some values, as a real loader would
  char *copy = strdup(s);
  if (!copy)
    return false;
  return mxmlSetCustom(node, copy, cust_free, NULL);
}

static char *cust_save(void *cbdata, mxml_node_t *node)
{
  (void)cbdata;
  const char *s = (const char *)mxmlGetCustom(node);
  return s ? strdup(s) : NULL;
}

static int entity_cb(void *cbdata, const char *name)
{
  (void)cbdata;
  if (!strcmp(name, "euro"))
    return 0x20ac;
  if (!strcmp(name, "nbsp"))
    return 0xa0;
  if (!strcmp(name, "copy"))
    return 0xa9;
  if (!strcmp(name, "max"))
    return 0x10ffff;
  if (!strcmp(name, "nul"))
    return 0;
  return -1;
}

static mxml_type_t type_cb(void *cbdata, mxml_node_t *node)
{
  (void)cbdata;
  const char *name = mxmlGetElement(node);
  if (name && name[0] == 'c')
    return MXML_TYPE_CUSTOM;
  if (name && name[0] == 'o')
    return MXML_TYPE_OPAQUE;
  return MXML_TYPE_TEXT;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  if (size < 2)
    return 0;

  reader_t r = {data + 2, size - 2, 0, (size_t)(data[0] % 64) + 1};
  uint8_t sel = data[1];

  mxml_options_t *opts = mxmlOptionsNew();
  mxmlOptionsSetErrorCallback(opts, fuzz_error_cb, NULL);
  if (sel & 1)
  {
    mxmlOptionsSetCustomCallbacks(opts, cust_load, cust_save, NULL);
    mxmlOptionsSetTypeCallback(opts, type_cb, NULL);
  }
  else
    mxmlOptionsSetTypeValue(opts, (sel & 4) ? MXML_TYPE_OPAQUE : MXML_TYPE_TEXT);
  if (sel & 2)
    mxmlOptionsSetEntityCallback(opts, entity_cb, NULL);

  mxml_node_t *xml = mxmlLoadIO(NULL, opts, read_cb, &r);
  if (xml)
  {
    (void)mxmlSaveIO(xml, opts, write_cb, NULL);
    fuzz_delete_tree(xml);
  }

  mxmlOptionsDelete(opts);
  return 0;
}
