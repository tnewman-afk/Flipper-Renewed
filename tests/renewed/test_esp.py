"""Run the actual backup and restore jobs against simulated flash and storage."""
from host import ROOT, exercise, section

APP = "applications/system/esp_backup/"
WORKER = APP + "esp_backup_worker.c"
LIB = APP + "lib/esp-serial-flasher/"
fixture = (ROOT / "tests/renewed/esp_fixture.h").read_text()
exercise(fixture + section(WORKER, "static void esp_backup_md5_finish(", "static void\n    esp_backup_progress(")
         + section(WORKER, "static bool esp_backup_job_backup(", "static int32_t esp_backup_worker(")
         + (ROOT / "tests/renewed/esp_cases.h").read_text(), LIB + "src/md5_hash.c",
         includes=[LIB + "private_include"])
print("ESP staging, full-file integrity, collisions, short reads and cancellation passed")
