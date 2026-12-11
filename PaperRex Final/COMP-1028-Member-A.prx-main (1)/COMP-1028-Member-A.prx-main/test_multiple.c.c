#include <stdio.h>
#include "document.h"

int main()
{
    Document docs[3];

    const char *filenames[3] =
    {
        "documents/file1.txt",
        "documents/file2.txt",
        "documents/stopwords.txt"
    };

    int i;
    int j;

    for (i = 0; i < 3; i++)
    {
        if (!load_document(filenames[i], i + 1, &docs[i]))
        {
            printf("Failed to load: %s\n", filenames[i]);

            for (j = 0; j < i; j++)
                free_document(&docs[j]);

            return 1;
        }

        printf("\nDocument ID: %d\n", docs[i].doc_id);
        printf("Filename: %s\n", docs[i].filename);
        printf("Total terms: %d\n", docs[i].term_count);
        printf("Unique terms: %d\n", docs[i].unique_term_count);

        printf("Processed words: ");

        for (j = 0; j < docs[i].term_count; j++)
        {
            printf("%s ", docs[i].terms[j]);
        }

        printf("\n");
    }

    for (i = 0; i < 3; i++)
        free_document(&docs[i]);

    printf("\nAll documents loaded and released successfully!\n");

    return 0;
}