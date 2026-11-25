#include <stdio.h>
#include <string.h>

#define PASSWORD "hunter2"

int check_password(const char *input)
{
    return strcmp(input, PASSWORD) == 0;
}

int main(void)
{
    char buf[64];

    printf("Enter password: ");
    fflush(stdout);

    if (fgets(buf, sizeof(buf), stdin) == NULL)
        return 1;
    buf[strcspn(buf, "\n")] = '\0';

    if (check_password(buf))
        printf("Access granted\n");
    else
        printf("Access denied\n");

    return 0;
}
