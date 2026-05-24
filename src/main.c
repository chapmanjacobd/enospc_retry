#include "cli.h"
#include "supervisor.h"

#include <stdlib.h>

int main(int argc, char **argv) {
    struct cli_options options;
    int rc = parse_cli_options(argc, argv, &options);

    if (rc > 0) {
        return EXIT_SUCCESS;
    }
    if (rc < 0) {
        return EXIT_FAILURE;
    }

    return supervise_child(&options);
}
