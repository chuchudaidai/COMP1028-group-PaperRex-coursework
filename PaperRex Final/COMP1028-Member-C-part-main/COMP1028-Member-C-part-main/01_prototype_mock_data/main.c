#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define DOCUMENT_COUNT 3

void cleanQuery(char query[])
{
    int readPosition = 0;
    int writePosition = 0;
    int needSpace = 0;

    while (query[readPosition] != '\0' &&
           query[readPosition] != '\n')
    {
        unsigned char character =
            (unsigned char)query[readPosition];

        if (isalnum(character))
        {
            if (needSpace == 1 && writePosition > 0)
            {
                query[writePosition] = ' ';
                writePosition++;
            }

            query[writePosition] =
                (char)tolower(character);
            writePosition++;

            needSpace = 0;
        }
        else
        {
            needSpace = 1;
        }

        readPosition++;
    }

    query[writePosition] = '\0';
}

int main(void)
{
    char fileNames[DOCUMENT_COUNT][30] =
    {
        "climate.txt",
        "solar.txt",
        "ocean.txt"
    };

    char documentText[DOCUMENT_COUNT][100] =
    {
        "climate change renewable energy",
        "solar energy technology",
        "ocean conservation marine life"
    };

    double scores[DOCUMENT_COUNT] =
    {
        0.95,
        0.82,
        0.76
    };

    int resultPositions[DOCUMENT_COUNT];
    int resultCount = 0;

    int collectionLoaded = 0;
    int indexBuilt = 0;
    int choice = 0;

    char menuInput[100];
    char query[200];
    char lastQuery[200] = "";

    do
    {
        printf("\nCOMP1028 Member C Demo\n\n");
        printf("1. Load Collection\n");
        printf("2. Build Index\n");
        printf("3. Search\n");
        printf("4. Statistics\n");
        printf("5. Save Report\n");
        printf("6. Exit\n");
        printf("Choose one option (1-6): ");

        if (fgets(menuInput, sizeof(menuInput), stdin) == NULL)
        {
            printf("\nInput ended.\n");
            break;
        }

        {
            char extraCharacter;

            if (sscanf(menuInput, "%d %c",
                       &choice, &extraCharacter) != 1)
            {
                printf("Please enter a number from 1 to 6.\n");
                choice = 0;
            }
            else if (choice < 1 || choice > 6)
            {
                printf("Invalid option. Please choose from 1 to 6.\n");
            }
            else if (choice == 1)
            {
                collectionLoaded = 1;
                indexBuilt = 0;

                printf("Mock collection loaded.\n");
                printf("Number of documents: %d\n", DOCUMENT_COUNT);
            }
            else if (choice == 2)
            {
                if (collectionLoaded == 0)
                {
                    printf("Please load the collection first.\n");
                }
                else
                {
                    indexBuilt = 1;
                    printf("Mock index built successfully.\n");
                }
            }
            else if (choice == 3)
            {
                if (indexBuilt == 0)
                {
                    printf("Please load the collection and build the index first.\n");
                }
                else
                {
                    resultCount = 0;
                    lastQuery[0] = '\0';

                    printf("Enter your search query: ");

                    if (fgets(query, sizeof(query), stdin) == NULL)
                    {
                        query[0] = '\0';
                    }

                    cleanQuery(query);

                    if (query[0] == '\0')
                    {
                        printf("The search query cannot be empty.\n");
                    }
                    else
                    {
                        strcpy(lastQuery, query);

                        for (int i = 0; i < DOCUMENT_COUNT; i++)
                        {
                            if (strstr(documentText[i], query) != NULL)
                            {
                                resultPositions[resultCount] = i;
                                resultCount++;
                            }
                        }

                        if (resultCount == 0)
                        {
                            printf("No matching documents found.\n");
                        }
                        else
                        {
                            printf("\nSearch results for: %s\n", lastQuery);
                            printf("Rank  Filename       Score\n");

                            for (int i = 0; i < resultCount; i++)
                            {
                                int documentNumber =
                                    resultPositions[i];

                                printf("%-5d %-14s %.2f\n",
                                       i + 1,
                                       fileNames[documentNumber],
                                       scores[documentNumber]);
                            }
                        }
                    }
                }
            }
            else if (choice == 4)
            {
                printf("\nStatistics\n");
                printf("Documents in mock collection: %d\n",
                       DOCUMENT_COUNT);

                if (collectionLoaded == 1)
                {
                    printf("Collection loaded: Yes\n");
                }
                else
                {
                    printf("Collection loaded: No\n");
                }

                if (indexBuilt == 1)
                {
                    printf("Index built: Yes\n");
                }
                else
                {
                    printf("Index built: No\n");
                }

                printf("Results from last search: %d\n",
                       resultCount);
            }
            else if (choice == 5)
            {
                int textSaved = 0;
                int csvSaved = 0;
                FILE *textFile;
                FILE *csvFile;

                textFile = fopen("report.txt", "w");

                if (textFile != NULL)
                {
                    fprintf(textFile, "COMP1028 Search Report\n");
                    fprintf(textFile, "Query: %s\n", lastQuery);
                    fprintf(textFile, "Documents: %d\n",
                            DOCUMENT_COUNT);
                    fprintf(textFile, "Results: %d\n\n",
                            resultCount);

                    fprintf(textFile,
                            "Rank  Filename       Score\n");

                    for (int i = 0; i < resultCount; i++)
                    {
                        int documentNumber =
                            resultPositions[i];

                        fprintf(textFile, "%-5d %-14s %.2f\n",
                                i + 1,
                                fileNames[documentNumber],
                                scores[documentNumber]);
                    }

                    fclose(textFile);
                    textSaved = 1;
                }

                csvFile = fopen("report.csv", "w");

                if (csvFile != NULL)
                {
                    fprintf(csvFile, "Rank,Filename,Score\n");

                    for (int i = 0; i < resultCount; i++)
                    {
                        int documentNumber =
                            resultPositions[i];

                        fprintf(csvFile, "%d,%s,%.2f\n",
                                i + 1,
                                fileNames[documentNumber],
                                scores[documentNumber]);
                    }

                    fclose(csvFile);
                    csvSaved = 1;
                }

                if (textSaved == 1)
                {
                    printf("Saved report.txt\n");
                }
                else
                {
                    printf("Could not save report.txt\n");
                }

                if (csvSaved == 1)
                {
                    printf("Saved report.csv\n");
                }
                else
                {
                    printf("Could not save report.csv\n");
                }
            }
            else if (choice == 6)
            {
                printf("Exiting...\n");
            }
        }

    } while (choice != 6);

    printf("Goodbye\n");

    return 0;
}