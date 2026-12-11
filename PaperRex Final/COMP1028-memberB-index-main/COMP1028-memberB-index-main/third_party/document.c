#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "document.h"

/* Stop word list */
static const char *stop_words[] =
{
    "a", "an", "and", "are", "as",
    "at", "be", "been", "but", "by",
    "for", "from", "had", "has", "have",
    "he", "her", "his", "i", "in",
    "is", "it", "its", "of", "on",
    "or", "our", "she", "that", "the",
    "their", "them", "there", "they", "this",
    "to", "was", "we", "were", "will",
    "with", "you", "your"
};

/* Check whether a word is a stop word */
static int is_stop_word(const char *word)
{
    int i;
    int count = sizeof(stop_words) / sizeof(stop_words[0]);

    for (i = 0; i < count; i++)
    {
        if (strcmp(word, stop_words[i]) == 0)
            return 1;
    }

    return 0;
}

/* Add one word to the document */
static int add_term(Document *doc, const char *word)
{
    char **new_terms;
    char *copy;

    copy = malloc(strlen(word) + 1);

    if (copy == NULL)
        return 0;

    strcpy(copy, word);

    new_terms = realloc(
        doc->terms,
        (doc->term_count + 1) * sizeof(char *)
    );

    if (new_terms == NULL)
    {
        free(copy);
        return 0;
    }

    doc->terms = new_terms;
    doc->terms[doc->term_count] = copy;
    doc->term_count++;

    return 1;
}

/* Compare words for sorting */
static int compare_words(const void *a, const void *b)
{
    const char *word1 = *(const char **)a;
    const char *word2 = *(const char **)b;

    return strcmp(word1, word2);
}

/* Count unique words */
static int count_unique_terms(Document *doc)
{
    char **copy;
    int unique = 0;
    int i;

    if (doc->term_count == 0)
        return 0;

    copy = malloc(doc->term_count * sizeof(char *));

    if (copy == NULL)
        return -1;

    for (i = 0; i < doc->term_count; i++)
        copy[i] = doc->terms[i];

    qsort(copy, doc->term_count,
          sizeof(char *), compare_words);

    for (i = 0; i < doc->term_count; i++)
    {
        if (i == 0 || strcmp(copy[i], copy[i - 1]) != 0)
            unique++;
    }

    free(copy);

    return unique;
}

/* Read and tokenize a text document */
int load_document(const char *filename, int doc_id, Document *doc)
{
    FILE *file;
    int ch;
    int length = 0;
    char word[256];
    int unique;

    if (filename == NULL || doc == NULL)
        return 0;

    doc->doc_id = doc_id;
    doc->term_count = 0;
    doc->unique_term_count = 0;
    doc->terms = NULL;

    strncpy(doc->filename, filename, MAX_FILENAME - 1);
    doc->filename[MAX_FILENAME - 1] = '\0';

    file = fopen(filename, "r");

    if (file == NULL)
    {
        printf("Cannot open file: %s\n", filename);
        return 0;
    }

    while ((ch = fgetc(file)) != EOF)
    {
        if (isalpha((unsigned char)ch))
        {
            if (length < 255)
            {
                word[length] =
                    (char)tolower((unsigned char)ch);

                length++;
            }
        }
        else
        {
            if (length > 0)
{
    word[length] = '\0';

    if (!is_stop_word(word))
    {
        if (!add_term(doc, word))
        {
            fclose(file);
            free_document(doc);
            return 0;
        }
    }

    length = 0;
}
        }
    }

    if (ferror(file))
    {
        fclose(file);
        free_document(doc);
        return 0;
    }

    fclose(file);

    /* Process the final word */
if (length > 0)
{
    word[length] = '\0';

    if (!is_stop_word(word))
    {
        if (!add_term(doc, word))
        {
            free_document(doc);
            return 0;
        }
    }
}

    unique = count_unique_terms(doc);

    if (unique < 0)
    {
        free_document(doc);
        return 0;
    }

    doc->unique_term_count = unique;

    return 1;
}

/* Free allocated memory */
void free_document(Document *doc)
{
    int i;

    if (doc == NULL)
        return;

    for (i = 0; i < doc->term_count; i++)
        free(doc->terms[i]);

    free(doc->terms);

    doc->terms = NULL;
    doc->term_count = 0;
    doc->unique_term_count = 0;
}