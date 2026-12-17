// mxmlLoadString() in SAX mode (mxmlOptionsSetSAXCallback). Byte 0 picks the
// callback's policy, following the patterns in mxml's documentation:
//   0: retain nothing (stream processing)
//   1: retain every node except on ELEMENT_CLOSE (simulated in-memory load)
//   2: retain some elements and the data of retained parents
//   3: stop the load (return false) after N events, N from byte 1
#include "fuzz_common.h"

typedef struct
{
  int mode;
  int limit;
  int count;
} sax_state_t;

static bool sax_cb(void *cbdata, mxml_node_t *node, mxml_sax_event_t event)
{
  sax_state_t *st = (sax_state_t *)cbdata;

  st->count++;

  switch (st->mode)
  {
    case 1:
      if (event != MXML_SAX_EVENT_ELEMENT_CLOSE)
        mxmlRetain(node);
      break;

    case 2:
      if (event == MXML_SAX_EVENT_ELEMENT_OPEN)
      {
        const char *name = mxmlGetElement(node);
        if (name && (name[0] & 1))
          mxmlRetain(node);
      }
      else if (event == MXML_SAX_EVENT_DECLARATION || event == MXML_SAX_EVENT_DIRECTIVE)
        mxmlRetain(node);
      else if (event == MXML_SAX_EVENT_DATA)
      {
        if (mxmlGetRefCount(mxmlGetParent(node)) > 1)
          mxmlRetain(node);
      }
      break;

    case 3:
      if (st->count > st->limit)
        return false;
      break;

    default:
      break;
  }

  // Touch the node like a real consumer would.
  switch (mxmlGetType(node))
  {
    case MXML_TYPE_ELEMENT:
      (void)mxmlElementGetAttrCount(node);
      break;
    case MXML_TYPE_TEXT:
      (void)mxmlGetText(node, NULL);
      break;
    default:
      break;
  }

  return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  if (size < 2)
    return 0;

  sax_state_t st = {data[0] & 3, data[1], 0};
  char *s = fuzz_cstr(data + 2, size - 2);
  if (!s)
    return 0;

  mxml_options_t *opts = mxmlOptionsNew();
  mxmlOptionsSetErrorCallback(opts, fuzz_error_cb, NULL);
  mxmlOptionsSetTypeValue(opts, (data[0] & 4) ? MXML_TYPE_OPAQUE : MXML_TYPE_TEXT);
  mxmlOptionsSetSAXCallback(opts, sax_cb, &st);

  mxml_node_t *xml = mxmlLoadString(NULL, opts, s);
  if (xml)
  {
    if (st.mode == 1)
    {
      char *out = mxmlSaveAllocString(xml, opts);
      free(out);
    }
    fuzz_delete_tree(xml);
  }

  mxmlOptionsDelete(opts);
  free(s);
  return 0;
}
