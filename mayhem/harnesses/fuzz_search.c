// Load a document, then run the tree consumers over it: mxmlFindPath,
// mxmlFindElement, mxmlWalkNext/Prev, the mxmlGet* accessors, attribute
// enumeration/removal and mxmlIndexNew/Find/Enum.
//
// Input: "<query>\0<xml>". The query is up to four '\n'-separated strings:
// a FindPath path, an element name, an attribute name and an attribute value.
#include "fuzz_common.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  const uint8_t *nul = memchr(data, 0, size);
  if (!nul)
    return -1;

  size_t qlen = (size_t)(nul - data);
  char *q = fuzz_cstr(data, qlen);
  char *s = fuzz_cstr(nul + 1, size - qlen - 1);
  if (!q || !s)
  {
    free(q);
    free(s);
    return 0;
  }

  // Split the query into fields.
  char *f[4] = {NULL, NULL, NULL, NULL};
  char *p = q;
  for (int i = 0; i < 4 && p; i++)
  {
    f[i] = p;
    p = strchr(p, '\n');
    if (p)
      *p++ = '\0';
  }
  const char *path = f[0];
  const char *elem = (f[1] && *f[1]) ? f[1] : NULL;
  const char *attr = (f[2] && *f[2]) ? f[2] : NULL;
  const char *value = (f[3] && *f[3]) ? f[3] : NULL;

  mxml_options_t *opts = mxmlOptionsNew();
  mxmlOptionsSetErrorCallback(opts, fuzz_error_cb, NULL);
  mxmlOptionsSetTypeValue(opts, MXML_TYPE_TEXT);

  mxml_node_t *xml = mxmlLoadString(NULL, opts, s);
  if (xml)
  {
    mxml_node_t *n;

    if (path)
    {
      n = mxmlFindPath(xml, path);
      if (n)
        (void)mxmlGetType(n);
    }

    for (n = mxmlFindElement(xml, xml, elem, attr, value, MXML_DESCEND_ALL); n;
         n = mxmlFindElement(n, xml, elem, attr, value, MXML_DESCEND_ALL))
      (void)mxmlGetElement(n);

    n = mxmlFindElement(xml, xml, elem, attr, NULL, MXML_DESCEND_FIRST);
    if (n)
      (void)mxmlFindElement(n, xml, elem, NULL, NULL, MXML_DESCEND_NONE);

    // Walk forward through everything, calling the accessors.
    mxml_node_t *last = xml;
    for (n = xml; n; n = mxmlWalkNext(n, xml, MXML_DESCEND_ALL))
    {
      bool ws;
      last = n;
      (void)mxmlGetParent(n);
      (void)mxmlGetFirstChild(n);
      (void)mxmlGetLastChild(n);
      (void)mxmlGetNextSibling(n);
      (void)mxmlGetPrevSibling(n);
      (void)mxmlGetRefCount(n);
      switch (mxmlGetType(n))
      {
        case MXML_TYPE_ELEMENT:
        {
          size_t count = mxmlElementGetAttrCount(n);
          for (size_t i = 0; i < count; i++)
          {
            const char *name = NULL;
            (void)mxmlElementGetAttrByIndex(n, i, &name);
          }
          (void)mxmlGetElement(n);
          if (attr)
            (void)mxmlElementGetAttr(n, attr);
          break;
        }
        case MXML_TYPE_TEXT:
          (void)mxmlGetText(n, &ws);
          break;
        case MXML_TYPE_CDATA:
          (void)mxmlGetCDATA(n);
          break;
        case MXML_TYPE_COMMENT:
          (void)mxmlGetComment(n);
          break;
        case MXML_TYPE_DECLARATION:
          (void)mxmlGetDeclaration(n);
          break;
        case MXML_TYPE_DIRECTIVE:
          (void)mxmlGetDirective(n);
          break;
        default:
          break;
      }
    }
    // And backward.
    for (n = last; n; n = mxmlWalkPrev(n, xml, MXML_DESCEND_ALL))
      (void)mxmlGetType(n);

    // Indexes, with and without an attribute.
    mxml_index_t *ind = mxmlIndexNew(xml, elem, attr);
    if (ind)
    {
      (void)mxmlIndexGetCount(ind);
      for (n = mxmlIndexFind(ind, elem, value); n; n = mxmlIndexFind(ind, elem, value))
        (void)mxmlGetElement(n);
      mxmlIndexReset(ind);
      while ((n = mxmlIndexEnum(ind)) != NULL)
        (void)mxmlGetElement(n);
      mxmlIndexDelete(ind);
    }
    ind = mxmlIndexNew(xml, NULL, NULL);
    if (ind)
    {
      (void)mxmlIndexFind(ind, elem, NULL);
      mxmlIndexDelete(ind);
    }

    // Remove the named attribute everywhere, then save.
    if (attr)
    {
      for (n = mxmlFindElement(xml, xml, NULL, attr, NULL, MXML_DESCEND_ALL); n;
           n = mxmlFindElement(n, xml, NULL, attr, NULL, MXML_DESCEND_ALL))
        mxmlElementClearAttr(n, attr);
    }
    char *out = mxmlSaveAllocString(xml, opts);
    free(out);

    fuzz_delete_tree(xml);
  }

  mxmlOptionsDelete(opts);
  free(q);
  free(s);
  return 0;
}
