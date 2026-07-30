/****************************************************************************
** Meta object code from reading C++ file 'gitrepositorymanager.h'
**
** Created by: The Qt Meta Object Compiler version 67 (Qt 5.12.12)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../src/gitrepositorymanager.h"
#include <QtCore/qbytearray.h>
#include <QtCore/qmetatype.h>
#include <QtCore/QList>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'gitrepositorymanager.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 67
#error "This file was generated using the moc from 5.12.12. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

QT_BEGIN_MOC_NAMESPACE
QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
struct qt_meta_stringdata_GitRepositoryManager_t {
    QByteArrayData data[47];
    char stringdata0[630];
};
#define QT_MOC_LITERAL(idx, ofs, len) \
    Q_STATIC_BYTE_ARRAY_DATA_HEADER_INITIALIZER_WITH_OFFSET(len, \
    qptrdiff(offsetof(qt_meta_stringdata_GitRepositoryManager_t, stringdata0) + ofs \
        - idx * sizeof(QByteArrayData)) \
    )
static const qt_meta_stringdata_GitRepositoryManager_t qt_meta_stringdata_GitRepositoryManager = {
    {
QT_MOC_LITERAL(0, 0, 20), // "GitRepositoryManager"
QT_MOC_LITERAL(1, 21, 15), // "gitVersionReady"
QT_MOC_LITERAL(2, 37, 0), // ""
QT_MOC_LITERAL(3, 38, 7), // "version"
QT_MOC_LITERAL(4, 46, 16), // "repositoryOpened"
QT_MOC_LITERAL(5, 63, 4), // "path"
QT_MOC_LITERAL(6, 68, 17), // "repositoryCleared"
QT_MOC_LITERAL(7, 86, 13), // "statusUpdated"
QT_MOC_LITERAL(8, 100, 20), // "QList<GitFileStatus>"
QT_MOC_LITERAL(9, 121, 8), // "statuses"
QT_MOC_LITERAL(10, 130, 6), // "branch"
QT_MOC_LITERAL(11, 137, 15), // "branchesUpdated"
QT_MOC_LITERAL(12, 153, 8), // "branches"
QT_MOC_LITERAL(13, 162, 13), // "currentBranch"
QT_MOC_LITERAL(14, 176, 14), // "commitsUpdated"
QT_MOC_LITERAL(15, 191, 17), // "QList<CommitInfo>"
QT_MOC_LITERAL(16, 209, 7), // "commits"
QT_MOC_LITERAL(17, 217, 6), // "append"
QT_MOC_LITERAL(18, 224, 7), // "hasMore"
QT_MOC_LITERAL(19, 232, 9), // "diffReady"
QT_MOC_LITERAL(20, 242, 5), // "title"
QT_MOC_LITERAL(21, 248, 7), // "content"
QT_MOC_LITERAL(22, 256, 9), // "truncated"
QT_MOC_LITERAL(23, 266, 18), // "commitDetailsReady"
QT_MOC_LITERAL(24, 285, 16), // "commitFilesReady"
QT_MOC_LITERAL(25, 302, 4), // "hash"
QT_MOC_LITERAL(26, 307, 23), // "QList<CommitFileChange>"
QT_MOC_LITERAL(27, 331, 5), // "files"
QT_MOC_LITERAL(28, 337, 17), // "commitFilesFailed"
QT_MOC_LITERAL(29, 355, 7), // "message"
QT_MOC_LITERAL(30, 363, 19), // "commitFileDiffReady"
QT_MOC_LITERAL(31, 383, 8), // "oldLabel"
QT_MOC_LITERAL(32, 392, 8), // "newLabel"
QT_MOC_LITERAL(33, 401, 14), // "cloneCompleted"
QT_MOC_LITERAL(34, 416, 10), // "targetPath"
QT_MOC_LITERAL(35, 427, 19), // "remoteBranchesReady"
QT_MOC_LITERAL(36, 447, 25), // "fetchRemoteBranchesFailed"
QT_MOC_LITERAL(37, 473, 12), // "errorMessage"
QT_MOC_LITERAL(38, 486, 25), // "sshAuthenticationRequired"
QT_MOC_LITERAL(39, 512, 13), // "repositoryUrl"
QT_MOC_LITERAL(40, 526, 18), // "previousPrivateKey"
QT_MOC_LITERAL(41, 545, 18), // "operationSucceeded"
QT_MOC_LITERAL(42, 564, 9), // "operation"
QT_MOC_LITERAL(43, 574, 14), // "operationError"
QT_MOC_LITERAL(44, 589, 23), // "terminalCommandRejected"
QT_MOC_LITERAL(45, 613, 11), // "busyChanged"
QT_MOC_LITERAL(46, 625, 4) // "busy"

    },
    "GitRepositoryManager\0gitVersionReady\0"
    "\0version\0repositoryOpened\0path\0"
    "repositoryCleared\0statusUpdated\0"
    "QList<GitFileStatus>\0statuses\0branch\0"
    "branchesUpdated\0branches\0currentBranch\0"
    "commitsUpdated\0QList<CommitInfo>\0"
    "commits\0append\0hasMore\0diffReady\0title\0"
    "content\0truncated\0commitDetailsReady\0"
    "commitFilesReady\0hash\0QList<CommitFileChange>\0"
    "files\0commitFilesFailed\0message\0"
    "commitFileDiffReady\0oldLabel\0newLabel\0"
    "cloneCompleted\0targetPath\0remoteBranchesReady\0"
    "fetchRemoteBranchesFailed\0errorMessage\0"
    "sshAuthenticationRequired\0repositoryUrl\0"
    "previousPrivateKey\0operationSucceeded\0"
    "operation\0operationError\0"
    "terminalCommandRejected\0busyChanged\0"
    "busy"
};
#undef QT_MOC_LITERAL

static const uint qt_meta_data_GitRepositoryManager[] = {

 // content:
       8,       // revision
       0,       // classname
       0,    0, // classinfo
      19,   14, // methods
       0,    0, // properties
       0,    0, // enums/sets
       0,    0, // constructors
       0,       // flags
      19,       // signalCount

 // signals: name, argc, parameters, tag, flags
       1,    1,  109,    2, 0x06 /* Public */,
       4,    1,  112,    2, 0x06 /* Public */,
       6,    0,  115,    2, 0x06 /* Public */,
       7,    2,  116,    2, 0x06 /* Public */,
      11,    2,  121,    2, 0x06 /* Public */,
      14,    3,  126,    2, 0x06 /* Public */,
      19,    3,  133,    2, 0x06 /* Public */,
      23,    3,  140,    2, 0x06 /* Public */,
      24,    2,  147,    2, 0x06 /* Public */,
      28,    2,  152,    2, 0x06 /* Public */,
      30,    5,  157,    2, 0x06 /* Public */,
      33,    1,  168,    2, 0x06 /* Public */,
      35,    1,  171,    2, 0x06 /* Public */,
      36,    1,  174,    2, 0x06 /* Public */,
      38,    4,  177,    2, 0x06 /* Public */,
      41,    2,  186,    2, 0x06 /* Public */,
      43,    2,  191,    2, 0x06 /* Public */,
      44,    1,  196,    2, 0x06 /* Public */,
      45,    1,  199,    2, 0x06 /* Public */,

 // signals: parameters
    QMetaType::Void, QMetaType::QString,    3,
    QMetaType::Void, QMetaType::QString,    5,
    QMetaType::Void,
    QMetaType::Void, 0x80000000 | 8, QMetaType::QString,    9,   10,
    QMetaType::Void, QMetaType::QStringList, QMetaType::QString,   12,   13,
    QMetaType::Void, 0x80000000 | 15, QMetaType::Bool, QMetaType::Bool,   16,   17,   18,
    QMetaType::Void, QMetaType::QString, QMetaType::QString, QMetaType::Bool,   20,   21,   22,
    QMetaType::Void, QMetaType::QString, QMetaType::QString, QMetaType::Bool,   20,   21,   22,
    QMetaType::Void, QMetaType::QString, 0x80000000 | 26,   25,   27,
    QMetaType::Void, QMetaType::QString, QMetaType::QString,   25,   29,
    QMetaType::Void, QMetaType::QString, QMetaType::QString, QMetaType::QString, QMetaType::QString, QMetaType::Bool,   20,   31,   32,   21,   22,
    QMetaType::Void, QMetaType::QString,   34,
    QMetaType::Void, QMetaType::QStringList,   12,
    QMetaType::Void, QMetaType::QString,   37,
    QMetaType::Void, QMetaType::QString, QMetaType::QString, QMetaType::QString, QMetaType::QString,   39,   34,   37,   40,
    QMetaType::Void, QMetaType::QString, QMetaType::QString,   42,   29,
    QMetaType::Void, QMetaType::QString, QMetaType::QString,   42,   29,
    QMetaType::Void, QMetaType::QString,   29,
    QMetaType::Void, QMetaType::Bool,   46,

       0        // eod
};

void GitRepositoryManager::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    if (_c == QMetaObject::InvokeMetaMethod) {
        auto *_t = static_cast<GitRepositoryManager *>(_o);
        Q_UNUSED(_t)
        switch (_id) {
        case 0: _t->gitVersionReady((*reinterpret_cast< const QString(*)>(_a[1]))); break;
        case 1: _t->repositoryOpened((*reinterpret_cast< const QString(*)>(_a[1]))); break;
        case 2: _t->repositoryCleared(); break;
        case 3: _t->statusUpdated((*reinterpret_cast< const QList<GitFileStatus>(*)>(_a[1])),(*reinterpret_cast< const QString(*)>(_a[2]))); break;
        case 4: _t->branchesUpdated((*reinterpret_cast< const QStringList(*)>(_a[1])),(*reinterpret_cast< const QString(*)>(_a[2]))); break;
        case 5: _t->commitsUpdated((*reinterpret_cast< const QList<CommitInfo>(*)>(_a[1])),(*reinterpret_cast< bool(*)>(_a[2])),(*reinterpret_cast< bool(*)>(_a[3]))); break;
        case 6: _t->diffReady((*reinterpret_cast< const QString(*)>(_a[1])),(*reinterpret_cast< const QString(*)>(_a[2])),(*reinterpret_cast< bool(*)>(_a[3]))); break;
        case 7: _t->commitDetailsReady((*reinterpret_cast< const QString(*)>(_a[1])),(*reinterpret_cast< const QString(*)>(_a[2])),(*reinterpret_cast< bool(*)>(_a[3]))); break;
        case 8: _t->commitFilesReady((*reinterpret_cast< const QString(*)>(_a[1])),(*reinterpret_cast< const QList<CommitFileChange>(*)>(_a[2]))); break;
        case 9: _t->commitFilesFailed((*reinterpret_cast< const QString(*)>(_a[1])),(*reinterpret_cast< const QString(*)>(_a[2]))); break;
        case 10: _t->commitFileDiffReady((*reinterpret_cast< const QString(*)>(_a[1])),(*reinterpret_cast< const QString(*)>(_a[2])),(*reinterpret_cast< const QString(*)>(_a[3])),(*reinterpret_cast< const QString(*)>(_a[4])),(*reinterpret_cast< bool(*)>(_a[5]))); break;
        case 11: _t->cloneCompleted((*reinterpret_cast< const QString(*)>(_a[1]))); break;
        case 12: _t->remoteBranchesReady((*reinterpret_cast< const QStringList(*)>(_a[1]))); break;
        case 13: _t->fetchRemoteBranchesFailed((*reinterpret_cast< const QString(*)>(_a[1]))); break;
        case 14: _t->sshAuthenticationRequired((*reinterpret_cast< const QString(*)>(_a[1])),(*reinterpret_cast< const QString(*)>(_a[2])),(*reinterpret_cast< const QString(*)>(_a[3])),(*reinterpret_cast< const QString(*)>(_a[4]))); break;
        case 15: _t->operationSucceeded((*reinterpret_cast< const QString(*)>(_a[1])),(*reinterpret_cast< const QString(*)>(_a[2]))); break;
        case 16: _t->operationError((*reinterpret_cast< const QString(*)>(_a[1])),(*reinterpret_cast< const QString(*)>(_a[2]))); break;
        case 17: _t->terminalCommandRejected((*reinterpret_cast< const QString(*)>(_a[1]))); break;
        case 18: _t->busyChanged((*reinterpret_cast< bool(*)>(_a[1]))); break;
        default: ;
        }
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        switch (_id) {
        default: *reinterpret_cast<int*>(_a[0]) = -1; break;
        case 3:
            switch (*reinterpret_cast<int*>(_a[1])) {
            default: *reinterpret_cast<int*>(_a[0]) = -1; break;
            case 0:
                *reinterpret_cast<int*>(_a[0]) = qRegisterMetaType< QList<GitFileStatus> >(); break;
            }
            break;
        case 5:
            switch (*reinterpret_cast<int*>(_a[1])) {
            default: *reinterpret_cast<int*>(_a[0]) = -1; break;
            case 0:
                *reinterpret_cast<int*>(_a[0]) = qRegisterMetaType< QList<CommitInfo> >(); break;
            }
            break;
        case 8:
            switch (*reinterpret_cast<int*>(_a[1])) {
            default: *reinterpret_cast<int*>(_a[0]) = -1; break;
            case 1:
                *reinterpret_cast<int*>(_a[0]) = qRegisterMetaType< QList<CommitFileChange> >(); break;
            }
            break;
        }
    } else if (_c == QMetaObject::IndexOfMethod) {
        int *result = reinterpret_cast<int *>(_a[0]);
        {
            using _t = void (GitRepositoryManager::*)(const QString & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::gitVersionReady)) {
                *result = 0;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QString & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::repositoryOpened)) {
                *result = 1;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)();
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::repositoryCleared)) {
                *result = 2;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QList<GitFileStatus> & , const QString & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::statusUpdated)) {
                *result = 3;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QStringList & , const QString & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::branchesUpdated)) {
                *result = 4;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QList<CommitInfo> & , bool , bool );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::commitsUpdated)) {
                *result = 5;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QString & , const QString & , bool );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::diffReady)) {
                *result = 6;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QString & , const QString & , bool );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::commitDetailsReady)) {
                *result = 7;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QString & , const QList<CommitFileChange> & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::commitFilesReady)) {
                *result = 8;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QString & , const QString & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::commitFilesFailed)) {
                *result = 9;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QString & , const QString & , const QString & , const QString & , bool );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::commitFileDiffReady)) {
                *result = 10;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QString & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::cloneCompleted)) {
                *result = 11;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QStringList & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::remoteBranchesReady)) {
                *result = 12;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QString & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::fetchRemoteBranchesFailed)) {
                *result = 13;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QString & , const QString & , const QString & , const QString & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::sshAuthenticationRequired)) {
                *result = 14;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QString & , const QString & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::operationSucceeded)) {
                *result = 15;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QString & , const QString & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::operationError)) {
                *result = 16;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(const QString & );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::terminalCommandRejected)) {
                *result = 17;
                return;
            }
        }
        {
            using _t = void (GitRepositoryManager::*)(bool );
            if (*reinterpret_cast<_t *>(_a[1]) == static_cast<_t>(&GitRepositoryManager::busyChanged)) {
                *result = 18;
                return;
            }
        }
    }
}

QT_INIT_METAOBJECT const QMetaObject GitRepositoryManager::staticMetaObject = { {
    &QObject::staticMetaObject,
    qt_meta_stringdata_GitRepositoryManager.data,
    qt_meta_data_GitRepositoryManager,
    qt_static_metacall,
    nullptr,
    nullptr
} };


const QMetaObject *GitRepositoryManager::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *GitRepositoryManager::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_meta_stringdata_GitRepositoryManager.stringdata0))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int GitRepositoryManager::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 19)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 19;
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 19)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 19;
    }
    return _id;
}

// SIGNAL 0
void GitRepositoryManager::gitVersionReady(const QString & _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)) };
    QMetaObject::activate(this, &staticMetaObject, 0, _a);
}

// SIGNAL 1
void GitRepositoryManager::repositoryOpened(const QString & _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)) };
    QMetaObject::activate(this, &staticMetaObject, 1, _a);
}

// SIGNAL 2
void GitRepositoryManager::repositoryCleared()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void GitRepositoryManager::statusUpdated(const QList<GitFileStatus> & _t1, const QString & _t2)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)) };
    QMetaObject::activate(this, &staticMetaObject, 3, _a);
}

// SIGNAL 4
void GitRepositoryManager::branchesUpdated(const QStringList & _t1, const QString & _t2)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)) };
    QMetaObject::activate(this, &staticMetaObject, 4, _a);
}

// SIGNAL 5
void GitRepositoryManager::commitsUpdated(const QList<CommitInfo> & _t1, bool _t2, bool _t3)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)), const_cast<void*>(reinterpret_cast<const void*>(&_t3)) };
    QMetaObject::activate(this, &staticMetaObject, 5, _a);
}

// SIGNAL 6
void GitRepositoryManager::diffReady(const QString & _t1, const QString & _t2, bool _t3)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)), const_cast<void*>(reinterpret_cast<const void*>(&_t3)) };
    QMetaObject::activate(this, &staticMetaObject, 6, _a);
}

// SIGNAL 7
void GitRepositoryManager::commitDetailsReady(const QString & _t1, const QString & _t2, bool _t3)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)), const_cast<void*>(reinterpret_cast<const void*>(&_t3)) };
    QMetaObject::activate(this, &staticMetaObject, 7, _a);
}

// SIGNAL 8
void GitRepositoryManager::commitFilesReady(const QString & _t1, const QList<CommitFileChange> & _t2)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)) };
    QMetaObject::activate(this, &staticMetaObject, 8, _a);
}

// SIGNAL 9
void GitRepositoryManager::commitFilesFailed(const QString & _t1, const QString & _t2)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)) };
    QMetaObject::activate(this, &staticMetaObject, 9, _a);
}

// SIGNAL 10
void GitRepositoryManager::commitFileDiffReady(const QString & _t1, const QString & _t2, const QString & _t3, const QString & _t4, bool _t5)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)), const_cast<void*>(reinterpret_cast<const void*>(&_t3)), const_cast<void*>(reinterpret_cast<const void*>(&_t4)), const_cast<void*>(reinterpret_cast<const void*>(&_t5)) };
    QMetaObject::activate(this, &staticMetaObject, 10, _a);
}

// SIGNAL 11
void GitRepositoryManager::cloneCompleted(const QString & _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)) };
    QMetaObject::activate(this, &staticMetaObject, 11, _a);
}

// SIGNAL 12
void GitRepositoryManager::remoteBranchesReady(const QStringList & _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)) };
    QMetaObject::activate(this, &staticMetaObject, 12, _a);
}

// SIGNAL 13
void GitRepositoryManager::fetchRemoteBranchesFailed(const QString & _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)) };
    QMetaObject::activate(this, &staticMetaObject, 13, _a);
}

// SIGNAL 14
void GitRepositoryManager::sshAuthenticationRequired(const QString & _t1, const QString & _t2, const QString & _t3, const QString & _t4)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)), const_cast<void*>(reinterpret_cast<const void*>(&_t3)), const_cast<void*>(reinterpret_cast<const void*>(&_t4)) };
    QMetaObject::activate(this, &staticMetaObject, 14, _a);
}

// SIGNAL 15
void GitRepositoryManager::operationSucceeded(const QString & _t1, const QString & _t2)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)) };
    QMetaObject::activate(this, &staticMetaObject, 15, _a);
}

// SIGNAL 16
void GitRepositoryManager::operationError(const QString & _t1, const QString & _t2)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)), const_cast<void*>(reinterpret_cast<const void*>(&_t2)) };
    QMetaObject::activate(this, &staticMetaObject, 16, _a);
}

// SIGNAL 17
void GitRepositoryManager::terminalCommandRejected(const QString & _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)) };
    QMetaObject::activate(this, &staticMetaObject, 17, _a);
}

// SIGNAL 18
void GitRepositoryManager::busyChanged(bool _t1)
{
    void *_a[] = { nullptr, const_cast<void*>(reinterpret_cast<const void*>(&_t1)) };
    QMetaObject::activate(this, &staticMetaObject, 18, _a);
}
QT_WARNING_POP
QT_END_MOC_NAMESPACE
