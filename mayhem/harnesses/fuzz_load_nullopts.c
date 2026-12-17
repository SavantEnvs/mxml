// mxmlLoadString()/mxmlSaveAllocString() with options == NULL (the documented
// "use defaults" form): default TEXT values and error reporting without an
// options object (_mxml_error(NULL, ...)).
#include "fuzz_common.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  char *s = fuzz_cstr(data, size);
  if (!s)
    return 0;

  mxml_node_t *xml = mxmlLoadString(NULL, NULL, s);
  if (xml)
  {
    char *out = mxmlSaveAllocString(xml, NULL);
    free(out);
    fuzz_delete_tree(xml);
  }

  free(s);
  return 0;
}
