# coredll functions the service needs on top of the SDK's spec/coredll.spec.
# The same five that SPAppstore imports, which start on a car. Everything newer is looked up at run time (unit_ihu.c).
@dll COREDLL.dll
BOOL MoveFileW(LPCWSTR from, LPCWSTR to);
BOOL RemoveDirectoryW(LPCWSTR name);
BOOL GetDiskFreeSpaceExW(LPCWSTR dir, void *avail, void *total, void *free);
void GetSystemTime(void *st);
int WideCharToMultiByte(UINT cp, DWORD flags, LPCWSTR s, int n, char *out, int outn, const char *dflt, BOOL *used);
