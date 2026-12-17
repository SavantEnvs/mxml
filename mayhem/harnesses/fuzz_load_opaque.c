// mxmlLoadString() with MXML_TYPE_OPAQUE values, then save the tree back to a
// string. Byte 0 selects whether the document is loaded on its own or as a
// fragment under an existing parent element (mxmlLoadString's `top` argument).
#include "fuzz_common.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  if (size < 1)
    return 0;

  uint8_t sel = data[0];
  char *s = fuzz_cstr(data + 1, size - 1);
  if (!s)
    return 0;

  mxml_options_t *opts = mxmlOptionsNew();
  mxmlOptionsSetErrorCallback(opts, fuzz_error_cb, NULL);
  mxmlOptionsSetTypeValue(opts, MXML_TYPE_OPAQUE);
  if (sel & 2)
    mxmlOptionsSetWrapMargin(opts, (sel >> 2) * 4);

  mxml_node_t *top = NULL;
  if (sel & 1)
  {
    top = mxmlNewXML("1.0");
    mxmlNewElement(top, "root");
  }

  mxml_node_t *xml = mxmlLoadString(top ? mxmlGetLastChild(top) : NULL, opts, s);
  mxml_node_t *save = top ? top : xml;
  if (save)
  {
    char *out = mxmlSaveAllocString(save, opts);
    free(out);
  }

  if (top)
    mxmlDelete(top);
  else
    fuzz_delete_tree(xml);

  mxmlOptionsDelete(opts);
  free(s);
  return 0;
}
