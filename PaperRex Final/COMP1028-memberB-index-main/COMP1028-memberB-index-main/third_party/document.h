#ifndef DOCUMENT_H
#define DOCUMENT_H

#define MAX_FILENAME 256

typedef struct
{
    int doc_id;
    char filename[MAX_FILENAME];
    char **terms;
    int term_count;
    int unique_term_count;

} Document;

/* Load a text document */
int load_document(const char *filename, int doc_id, Document *doc);

/* Release document memory */
void free_document(Document *doc);

#endif