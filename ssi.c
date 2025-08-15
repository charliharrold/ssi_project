#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <signal.h>

#define MAX_LINE_LENGTH 1024

struct BackgroundJob
{
    pid_t pid;
    char command[MAX_LINE_LENGTH];
    char location[MAX_LINE_LENGTH];
    struct BackgroundJob *next;
} BackgroundJob;

struct BackgroundJob *backgroundJobs = NULL; // start of linked list

/**
 * @brief Prints the prompt to the user.
 *
 * @return void
 */
void printPrompt()
{
    char currentDirectory[MAX_LINE_LENGTH];
    char hostname[MAX_LINE_LENGTH];
    char *username;

    getcwd(currentDirectory, MAX_LINE_LENGTH);
    username = getlogin();
    gethostname(hostname, MAX_LINE_LENGTH);

    printf("%s@%s: %s > ", username, hostname, currentDirectory);
    fflush(stdout);
}

/**
 * @brief Prints the current background processes.
 *
 * @return void
 */
void bglist()
{
    struct BackgroundJob *current = backgroundJobs;
    int count = 0;

    while (current)
    {
        printf("%d: %s/%s\n", current->pid, current->location, current->command);
        current = current->next;
        count++;
    }
    printf("Total Background jobs: %d\n", count);
}

/**
 * @brief Checks if background jobs have terminated.
 *
 * @return void
 */
void checkBackgroundJobs()
{
    struct BackgroundJob *current = backgroundJobs;
    struct BackgroundJob *prev = NULL;

    // go through all processes in linked list
    while (current)
    {
        if (waitpid(current->pid, NULL, WNOHANG) > 0)
        {
            // <pid>: <program> <parameters> has terminated.
            printf("%d: %s/%s has terminated.\n", current->pid, current->location, current->command);

            if (prev)
            {
                prev->next = current->next;
            }
            else
            {
                backgroundJobs = current->next;
            }

            free(current);
            current = (prev) ? prev->next : backgroundJobs;
        }
        else // nothing has terminated
        {
            prev = current;
            current = current->next;
        }
    }
}

/**
 * @brief Stops program from terminating with ctrl+C.
 *
 * @param sig Signal number.
 *
 * @return void
 */
void handleSignal(int sig)
{
    // this means control C will just do ^C and then go to the next line
    // with the prompt rather than killing the program
    fflush(stdout);
}

/**
 * @brief Gets the command from the user.
 *
 * @param command To store the command from the user.
 *
 * @return void
 */
void getUserCommand(char *command)
{
    if (fgets(command, MAX_LINE_LENGTH, stdin) == NULL)
    {
        exit(EXIT_SUCCESS);
    }
    // replace new line with null terminator
    command[strcspn(command, "\n")] = '\0';
}

/**
 * @brief Parses the user command.
 *
 * @param command The command to parse.
 * @param args Stores the tokenized command.
 *
 * @return void
 */
void parseCommand(char *command, char *args[])
{
    int numberArguments = 0;
    char *token = strtok(command, " ");

    while (token && numberArguments < MAX_LINE_LENGTH)
    {
        args[numberArguments++] = token;
        token = strtok(NULL, " ");
    }
    args[numberArguments] = NULL;
}

/**
 * @brief Handles changing the directory.
 *
 * @param path The directory to change into.
 *
 * @return void
 */
void changeDirectory(char *path)
{
    // handle the case with no path or ~ path
    if (path == NULL)
    {
        path = getenv("HOME");
    }

    // copilot
    if (path[0] == '~')
    {
        char expandedPath[MAX_LINE_LENGTH];
        snprintf(expandedPath, MAX_LINE_LENGTH, "%s%s", getenv("HOME"), path + 1);
        path = expandedPath;
    }

    if (chdir(path) != 0)
    {
        printf("cd: %s: No such file or directory\n", path);
    }
}

/**
 * @brief Executes the user command.
 *
 * @param args The commands to be executed.
 * @param background Whether this process should be done in the background.
 *
 * @return void
 */
void executeCommand(char *args[], int background, char *wholeLine)
{
    // do nothing if no command
    if (args[0] == NULL)
    {
        return;
    }

    // handle cd command separately
    if (strcmp(args[0], "cd") == 0)
    {
        changeDirectory(args[1]);
        return;
    }

    pid_t pid = fork();
    if (pid == 0)
    {
        if (background)
        {
            // copilot
            freopen("/dev/null", "r", stdin);
            freopen("/dev/null", "w", stdout);
            freopen("/dev/null", "w", stderr);
        }

        execvp(args[0], args);
        // Execute arbitrary external programs, and prints <name>: No such file or directory
        // when the requested external program doesn't exist.
        printf("%s: No such file or directory\n", args[0]);
        exit(EXIT_FAILURE);
    }
    else if (pid > 0)
    {
        // inside the parent process
        if (background)
        {
            char currentDirectory[MAX_LINE_LENGTH];
            getcwd(currentDirectory, MAX_LINE_LENGTH);

            // add background process to linked list
            struct BackgroundJob *newJob = malloc(sizeof(BackgroundJob));
            newJob->pid = pid;
            strcpy(newJob->command, wholeLine);
            strcpy(newJob->location, currentDirectory);
            newJob->next = backgroundJobs;
            backgroundJobs = newJob; // make process the new head of the list
        }
        else
        {
            waitpid(pid, NULL, 0);
        }
    }
}

int main()
{
    char command[MAX_LINE_LENGTH];
    char *args[MAX_LINE_LENGTH];
    char wholeLine[MAX_LINE_LENGTH];

    // https://www.tutorialspoint.com/c_standard_library/c_function_signal.htm
    signal(SIGINT, handleSignal);

    while (1)
    {
        // checkBackgroundJobs();
        printPrompt();
        getUserCommand(command);
        checkBackgroundJobs();
        strcpy(wholeLine, command + 3);

        // only do something if there's actually something there
        if (strlen(command) > 0)
        {
            if (strcmp(command, "exit") == 0)
            {
                exit(0);
            }
            else if (strcmp(command, "bglist") == 0)
            {
                bglist();
                continue;
            }

            int background = 0; // use int as a true/false
            if (strncmp(command, "bg ", 3) == 0)
            {
                // execute in the background, so need to tell executeCommands
                // have to update the command without the bg
                // this idea was given by Copilot
                background = 1;
                memmove(command, command + 3, strlen(command) - 2); // removes bg
            }

            parseCommand(command, args);
            executeCommand(args, background, wholeLine);
        }
    }

    return 0;
}

