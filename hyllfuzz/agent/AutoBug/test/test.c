#define VALUE 1
int g = 3, h;
// This is the main function
int main(int argc, char *argv[argc])
{
    // Vars
    i32 x /* comment */ = 0, y = x;
    x++;
    do
    {
        // Hello
        if (f(&x) > 0)
            printf("OK\n");     /* PRINT */
        /* World */
        x--;
    }
    while (x + y >= -7);
    argc += x + VALUE + g + CAT;

all:
    switch (argc)
    {
        case 1:
            fprintf("ONE\n");
            break;
        case 2:
            fprintf("TWO %d\n", argc + x);
            x += DOG;
            break;
        default:
            break;
    }
    goto all;

    for (;;)
        printf("LOOP!\n");

    return 0;
}

#include "test.h"

int g(struct S *s)
{
    return s->x + s->y;
}

