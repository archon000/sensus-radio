/* stick_logs.cpp - the helper thread: starts the service; and a way to the logs without a screen. */
#include "view.h"

wchar_t g_base[260];                               /* "\\HDD3\\Qt\\0x000000E7\\" */

static int copy_log(const wchar_t *stick, const wchar_t *name)
{
  static BYTE buf[4096];
  wchar_t from[320], to[320];
  DWORD n, put;
  int result = 1;
  wsprintfW(from, L"%sdata\\%s", g_base, name);
  wsprintfW(to, L"\\%s\\SensusRadio-logs\\%s", stick, name);
  HANDLE a = CreateFileW(from, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (a == INVALID_HANDLE_VALUE) return 0;
  HANDLE b = CreateFileW(to, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (b == INVALID_HANDLE_VALUE) {
    CloseHandle(a);
    return -1;
  }

  for (;;) {
    if (!ReadFile(a, buf, sizeof buf, &n, 0)) {
      result = -1;
      break;
    }
    if (!n) break;
    if (!WriteFile(b, buf, n, &put, 0) || put != n) {
      result = -1;
      break;
    }
  }
  if (!FlushFileBuffers(b))
    result = -1;
  CloseHandle(b);
  CloseHandle(a);
  return result;
}

enum { LOG_USB_NONE, LOG_USB_NO_OPT_IN, LOG_USB_COPIED, LOG_USB_FAILED };
static int g_last_log_usb_status = -1;

static void report_log_usb_status(int status)
{
  if (status == g_last_log_usb_status) return;
  g_last_log_usb_status = status;
  switch (status) {
    case LOG_USB_NONE:
      ihu_log(L"[radio] log export: no \\UH* USB mount found");
      break;
    case LOG_USB_NO_OPT_IN:
      ihu_log(L"[radio] log export: create SensusRadio-logs on the USB root to opt in");
      break;
    case LOG_USB_COPIED:
      ihu_log(L"[radio] log export: copied logs to the opted-in USB stick");
      break;
    case LOG_USB_FAILED:
      ihu_log(L"[radio] log export: a log file could not be copied");
      break;
  }
}

/* Copy only to a USB stick with an explicit SensusRadio-logs opt-in folder. */
void logs_to_stick()
{
  WIN32_FIND_DATAW fd;
  wchar_t path[320];
  int mounts = 0, opted_in = 0, copied = 0, failed = 0;
  HANDLE h = FindFirstFileW(L"\\UH*", &fd);
  if (h == INVALID_HANDLE_VALUE) {
    report_log_usb_status(LOG_USB_NONE);
    return;
  }
  do {
    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
    mounts++;
    wsprintfW(path, L"\\%s\\SensusRadio-logs", fd.cFileName);
    if (GetFileAttributesW(path) == 0xFFFFFFFFu) continue;
    opted_in++;
    {
      int rc = copy_log(fd.cFileName, L"view.log");
      if (rc > 0) copied++;
      else if (rc < 0) failed++;
    }
    {
      int rc = copy_log(fd.cFileName, L"radio-v2.log");
      if (rc > 0) copied++;
      else if (rc < 0) failed++;
    }
  } while (FindNextFileW(h, &fd));
  FindClose(h);

  if (failed)
    report_log_usb_status(LOG_USB_FAILED);
  else if (copied)
    report_log_usb_status(LOG_USB_COPIED);
  else if (mounts && !opted_in)
    report_log_usb_status(LOG_USB_NO_OPT_IN);
  else if (!mounts)
    report_log_usb_status(LOG_USB_NONE);
}

DWORD helper(void *)
{
    wchar_t path[320];

    wsprintfW(
        path,
        L"%sapp\\SensusRadioService.exe",
        g_base
    );

    ihu_log(
        L"[radio] service start: %d",
        (int)ihu_spawn(path, 0)
    );

    for (;;) {
        Sleep(15000);
        logs_to_stick();
    }
}