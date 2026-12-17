// mxmlLoadString() with a type callback that picks INTEGER / REAL / TEXT /
// OPAQUE / IGNORE value types per element, plus a whitespace callback and wrap
// margin on save (the typed parse + typed write paths).
#include "fuzz_common.h"
#include <stdio.h>

static mxml_type_t type_cb(void *cbdata, mxml_node_t *node)
{
  static const mxml_type_t types[] = {MXML_TYPE_INTEGER, MXML_TYPE_REAL, MXML_TYPE_TEXT,
                                      MXML_TYPE_OPAQUE, MXML_TYPE_INTEGER, MXML_TYPE_REAL,
                                      MXML_TYPE_TEXT, MXML_TYPE_IGNORE};
  unsigned sel = *(const uint8_t *)cbdata;
  const char *name = mxmlGetElement(node);
  const char *attr = mxmlElementGetAttr(node, "type");
  unsigned h = sel;

  // Like testmxml's type_cb: honour a type="..." attribute when present.
  if (attr)
  {
    if (!strcmp(attr, "integer"))
      return MXML_TYPE_INTEGER;
    if (!strcmp(attr, "real"))
      return MXML_TYPE_REAL;
    if (!strcmp(attr, "opaque"))
      return MXML_TYPE_OPAQUE;
    if (!strcmp(attr, "text"))
      return MXML_TYPE_TEXT;
  }

  for (; name && *name; name++)
    h = h * 31 + (unsigned char)*name;

  return types[h & 7];
}

static const char *ws_cb(void *cbdata, mxml_node_t *node, mxml_ws_t when)
{
  unsigned sel = *(const uint8_t *)cbdata;
  (void)node;
  if (!(sel & 0x40))
    return NULL;
  switch (when)
  {
    case MXML_WS_BEFORE_OPEN:
      return "\n  ";
    case MXML_WS_AFTER_OPEN:
      return "\n";
    case MXML_WS_BEFORE_CLOSE:
      return "\t";
    default:
      return NULL;
  }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  if (size < 2)
    return 0;

  uint8_t sel = data[0];
  uint8_t margin = data[1];
  char *s = fuzz_cstr(data + 2, size - 2);
  if (!s)
    return 0;

  mxml_options_t *opts = mxmlOptionsNew();
  mxmlOptionsSetErrorCallback(opts, fuzz_error_cb, NULL);
  mxmlOptionsSetTypeCallback(opts, type_cb, &sel);

  mxml_node_t *xml = mxmlLoadString(NULL, opts, s);
  if (xml)
  {
    char buf[4096];
    mxml_node_t *n;

    for (n = xml; n; n = mxmlWalkNext(n, xml, MXML_DESCEND_ALL))
    {
      switch (mxmlGetType(n))
      {
        case MXML_TYPE_INTEGER:
          (void)mxmlGetInteger(n);
          break;
        case MXML_TYPE_REAL:
          (void)mxmlGetReal(n);
          break;
        case MXML_TYPE_OPAQUE:
          (void)mxmlGetOpaque(n);
          break;
        default:
          break;
      }
    }

    mxmlOptionsSetWhitespaceCallback(opts, ws_cb, &sel);
    mxmlOptionsSetWrapMargin(opts, margin);
    (void)mxmlSaveString(xml, opts, buf, sizeof(buf));
    fuzz_delete_tree(xml);
  }

  mxmlOptionsDelete(opts);
  free(s);
  return 0;
}
