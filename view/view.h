/* view.h - what the files of the view process share */
#pragma once
#include <ihu/ihu.h>
#include "qt_min.h"

inline void *operator new(unsigned int, void *p) { return p; }

extern const QMetaObject *const qobject_meta_import __asm__("__imp_?staticMetaObject@QObject@@2UQMetaObject@@B");

/* shell.cpp */
class DiagShell;
DiagShell *shell_start(QQuickView *view);           /* before the QML is loaded */
void shell_qml_loaded(DiagShell *shell);            /* after it */

/* network.cpp */
bool permit_start();                                 /* false: the service cannot ask this view for the network */
void permit_stop();

/* stick_logs.cpp */
void logs_to_stick();                                /* the two logs, to a stick that has a folder "OpenIHU-Diagnostics-logs" */
DWORD helper(void *);                                /* thread: starts the service if the unit has not */
extern wchar_t g_base[260];                          /* the package folder, "\\HDD3\\Qt\\0x000000D1\\" */
