#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/types.h>
#include <sys/wait.h>


#define MAX_LINE 1024
#define MAX_ARGS 64
#define MAX_PIPES 16


int size_of_commands = 0;



//read the input string from the user, break it down and parse it.
char** read_user_input_and_parse(char** all_commands) 
{
    char *line = malloc(MAX_LINE);
    if (!line)
    {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    
    //input
    if (fgets(line, MAX_LINE, stdin) == NULL) 
    {
        free(line);
        return NULL;
    }
    
    //added to all_commands that will be required in the history
    all_commands[size_of_commands] = line;
    size_of_commands++;
    
    //use temp as each word
    char* temp = malloc(MAX_LINE);
    int pos = 0;
    
    //pointer to the array of strings where each array is that of a string broken up by spaces. its parsed
    char** parsed_words = malloc(MAX_ARGS * sizeof(char*));
    int final_counter = 0;
    for(int i = 0; line[i] != '\0'; i++)
    {
        if (line[i] != ' ' && line[i] != '\n')
        {
            temp[pos] = line[i];
            pos++;
        }
        else if (pos > 0)
        {
            temp[pos] = '\0';
            parsed_words[final_counter] = strdup(temp);
            final_counter++;
            pos = 0;
        }
    }
    if (pos > 0)
    {
        parsed_words[final_counter] = strdup(temp);
        final_counter++;
    }

    parsed_words[final_counter] = NULL;
    free(temp);
    return parsed_words;
}


//to execute pipe commands
int execute_piped_commands(char ***cmds, int cmd_count, time_t *durations, int *pids_out, time_t *start_times)
{
    time_t begin = time(NULL);
    start_times[size_of_commands - 1] = begin;
    int fd_pairs[MAX_PIPES][2];    
    pid_t child_pids[MAX_PIPES+1];  
    for (int k = 0; k < cmd_count - 1; k++)
    {
        if (pipe(fd_pairs[k]) < 0)
        {
            perror("pipe creation failed");
            return -1;
        }
    }
    for (int idx = 0; idx < cmd_count; idx++)
    {
        pid_t cpid = fork();
        if (cpid < 0)
        {
            perror("fork error");
            return -1;
        }
        else if (cpid == 0) 
        {
            if (idx > 0)
            {
                if (dup2(fd_pairs[idx - 1][0], STDIN_FILENO) < 0)
                {
                    perror("dup2 stdin failed");
                    exit(1);
                }
            }
            if (idx < cmd_count - 1)
            {
                if (dup2(fd_pairs[idx][1], STDOUT_FILENO) < 0)
                {
                    perror("dup2 stdout failed");
                    exit(1);
                }
            }
            for (int m = 0; m < cmd_count - 1; m++)
            {
                close(fd_pairs[m][0]);
                close(fd_pairs[m][1]);
            }

            execvp(cmds[idx][0], cmds[idx]);
            perror("execvp error");
            exit(1);
        }
        else
        {
            child_pids[idx] = cpid;
        }
    }

    for (int n = 0; n < cmd_count - 1; ++n)
    {
        close(fd_pairs[n][0]);
        close(fd_pairs[n][1]);
    }
    pid_t final_pid = child_pids[cmd_count - 1];
    for (int t = 0; t < cmd_count; ++t)
    {
        int stat;
        pid_t ret = waitpid(child_pids[t], &stat, 0);
        if (ret < 0)
        {
            perror("waitpid error");
        }
        else if (WIFEXITED(stat))
        {
            printf("Child %d exited, status %d\n", ret, WEXITSTATUS(stat));
        }
        else if (WIFSIGNALED(stat))
        {
            printf("Child %d killed by signal %d\n", ret, WTERMSIG(stat));
        }
        else
        {
            printf("Child %d ended abnormally\n", ret);
        }
    }
    durations[size_of_commands - 1] = time(NULL) - begin;
    pids_out[size_of_commands - 1] = final_pid;
    return 1;
}



//to execute non pipe commands
int create_process_and_run(char **args, time_t* exec_time, int* pid_arr, time_t* starting_time) 
{
    time_t start_time = time(NULL);
    starting_time[size_of_commands-1] = start_time;
    if (args[0] == NULL)
    {
        return 1;
    }

    pid_t pid = fork();

    if (pid < 0) 
    {
        perror("fork failed");
        exit(1);
    } 
    else if (pid == 0) 
    {
        execvp(args[0], args);
        perror("execvp failed");
        exit(1);
    } 
    else 
    {
        int status;
        pid_t ret = waitpid(pid, &status, 0);
        exec_time[size_of_commands-1] = time(NULL) - start_time;
        pid_arr[size_of_commands-1] = pid;
        if (ret < 0) 
        {
            perror("waitpid failed");
        } 
        else if (WIFEXITED(status)) 
        {
            printf("Child %d exited with code %d\n", ret, WEXITSTATUS(status));
        } 
        else if (WIFSIGNALED(status)) 
        {
            printf("Child %d terminated by signal %d\n", ret, WTERMSIG(status));
        } 
        else 
        {
            printf("Child %d terminated abnormally\n", ret);
        }
    }
}

int launch(char*** commands, char** command, char** all_commands, time_t* exec_time, int* pid_arr, time_t* starting_time, int pipe_count)
{
    //what to do when history
    if ((strcmp(command[0], "History") == 0 || strcmp(command[0], "history") == 0) && command[1] == NULL)
    {
        for(int i = 0; i < size_of_commands; i++)
        {
            printf("%s\n", all_commands[i]);
        }
        return 1;
    }

    //what to do when exit
    else if (strcmp(command[0], "exit") == 0 && command[1] == NULL)
    {
        for(int i = 0; i < size_of_commands; i++)
        {
            printf("Command: %s\n", all_commands[i]);
            printf("Time taken: %ld seconds \n", exec_time[i]);
            printf("Starting time: %ld\n", starting_time[i]);
            printf("Process id: %d\n", pid_arr[i]);
            printf("\n");
            printf("\n");
        }
        return(0);
    }

    //else execute the command based on whether it involves pipe or not.
    int status;
    if (pipe_count == 0)
    status = create_process_and_run(command, exec_time, pid_arr, starting_time);
    else
    status = execute_piped_commands(commands, pipe_count, exec_time, pid_arr, starting_time);
    return status;
}

void shell_loop()
{
    
    char** all_commands = malloc(10000 * sizeof(char*)); //assuming we wont give more than 10000 inputs
    time_t* exec_time = malloc(10000 * sizeof(time_t)); //assuming we wont give more than 10000 inputs
    time_t* starting_time = malloc(10000 * sizeof(time_t)); //assuming we wont give more than 10000 inputs
    int* pid_arr = malloc(10000 * sizeof(int)); //assuming we wont give more than 10000 inputs
    int status;
    do
    {
        printf("SkibidiShell:~$ ");
        char** command = read_user_input_and_parse(all_commands);

        //count pipes
        int pipe_count = 0;
        for(int i = 0; command[i] != NULL; i++)
        {
            if(strcmp(command[i], "|") == 0)
                pipe_count++;
        }

        //allocate memory where commands is like [["echo", "this", "is", "comment"], ["wc", "-l", "fib.c"]....]
        char*** commands = malloc((pipe_count + 1) * sizeof(char**));
        int cmd_index = 0;
        int arg_index = 0;
        
        commands[cmd_index] = malloc(MAX_ARGS * sizeof(char*));
        
        for(int i = 0; command[i] != NULL; i++)
        {
            if(strcmp(command[i], "|") == 0)
            {
                commands[cmd_index][arg_index] = NULL;
                cmd_index++;
                arg_index = 0;
                commands[cmd_index] = malloc(MAX_ARGS * sizeof(char*));
            }
            else
            {
                commands[cmd_index][arg_index] = strdup(command[i]);
                arg_index++;
            }
        }
        commands[cmd_index][arg_index] = NULL;
        status = launch(commands, command, all_commands, exec_time, pid_arr, starting_time, pipe_count+1);
    }
    while(status);
}

int main()
{
    shell_loop();
}