#ifndef REVC_CRASH_HANDLER_H
#define REVC_CRASH_HANDLER_H

void InstallCrashHandler(void);
void ReVCLogDiagnostic(const char *category, const char *file, const char *function, int line, const char *details);

#endif
