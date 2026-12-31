#include <assert.h>
#include <stdlib.h>

#include "perf_autosave.h"

int main(void) {
    char scratch[] = "autosave-recovery-XXXXXX";
    assert(mkdtemp(scratch));
    char dir[sizeof(scratch) + 1];
    snprintf(dir, sizeof(dir), "%s/", scratch);
    FILE *report = tmpfile();
    assert(report);
    const int passed = perf_autosave_run(report, dir);
    assert(rmdir(scratch) == 0);
    rewind(report);
    char rows[512] = {0};
    assert(fread(rows, 1, sizeof(rows) - 1, report) > 0);
    assert(fclose(report) == 0);
    puts(rows);
    assert(passed);
    assert(strstr(rows, "initial_checkpoint\tpass\t0\n"));
    assert(strstr(rows, "partial_write_preserves_checkpoint\tpass\t0\n"));
    assert(strstr(rows, "retry_installs_new_checkpoint\tpass\t0\n"));
    assert(strstr(rows, "interrupted_update_loads_backup\tpass\t0\n"));
    assert(strstr(rows, "rename_over_existing\tpass\t0\n"));
    assert(strstr(rows, "cleanup\tpass\t0\n"));
    return 0;
}
