
#include <stdlib.h>
#include <stdio.h>

/*
 * The main entry point of the program!
 */
int main(int argc, char **argv)
{
    int x = 0, y = 0;
    if (argv[1] != NULL)
    {
        x = atoi(argv[1]);
        if (argv[2] != NULL)
            y = atoi(argv[2]);
    }
    if (x >= y)
    {
        printf("%d >= %d\n", x, y);
        if (x == y)
        {
            printf("%d <= %d\n", x, y);
            printf("%d == %d\n", x, y);
        }
        if (x > y)
            printf("%d > %d\n", x, y);
        if (x != y)
            printf("%d !=%d\n", x, y);
    }
    if (x < y)
    {
        printf("%d <= %d\n", x, y);
        printf("%d < %d\n", x, y);
        if (x != y)
            printf("%d != %d\n", x, y);
    }
    printf("x = %d; y = %d\n", x, y);
    for (int i = 0; i < 2; i++)
    {
        if (i)
            printf("ONE\n");
        else
            printf("ZERO\n");
        switch (i)
        {
            case 0:
                printf("0\n");
                break;
            case 1:
                printf("1\n");
                break;
        }
    }
    for (int i = 0; i < 2; i++)
    {
        switch (x)
        {
            case 0:
                printf("x=ZERO\n");
                break;
            case 1:
                printf("x=ONE\n");
                break;
            case 2: case 3:
                printf("x=TWO\n");
                break;
            case 4:
                printf("x=FOUR\n");
                break;
            default:
                printf("x>FOUR\n");
                break;
        }
        x -= 2;
    }
    return 0;
}

