#include "app.h"
#include "config.h"

int main(int argc, char **argv) {
    AppConfig config;
    const ConfigParseResult parse_result = config_parse_args(&argc, &argv, &config);

    if (parse_result == CONFIG_PARSE_EXIT_OK) {
        return 0;
    }
    if (parse_result != CONFIG_PARSE_OK) {
        return 1;
    }

    const int exit_code = app_run(&config);
    config_clear(&config);
    return exit_code;
}
