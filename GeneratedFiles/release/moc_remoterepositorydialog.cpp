/****************************************************************************
** Meta object code from reading C++ file 'remoterepositorydialog.h'
**
** Created by: The Qt Meta Object Compiler version 67 (Qt 5.12.12)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../src/remoterepositorydialog.h"
#include <QtCore/qbytearray.h>
#include <QtCore/qmetatype.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'remoterepositorydialog.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 67
#error "This file was generated using the moc from 5.12.12. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

QT_BEGIN_MOC_NAMESPACE
QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
struct qt_meta_stringdata_RemoteRepositoryDialog_t {
    QByteArrayData data[8];
    char stringdata0[101];
};
#define QT_MOC_LITERAL(idx, ofs, len) \
    Q_STATIC_BYTE_ARRAY_DATA_HEADER_INITIALIZER_WITH_OFFSET(len, \
    qptrdiff(offsetof(qt_meta_stringdata_RemoteRepositoryDialog_t, stringdata0) + ofs \
        - idx * sizeof(QByteArrayData)) \
    )
static const qt_meta_stringdata_RemoteRepositoryDialog_t qt_meta_stringdata_RemoteRepositoryDialog = {
    {
QT_MOC_LITERAL(0, 0, 22), // "RemoteRepositoryDialog"
QT_MOC_LITERAL(1, 23, 12), // "onUrlChanged"
QT_MOC_LITERAL(2, 36, 0), // ""
QT_MOC_LITERAL(3, 37, 3), // "url"
QT_MOC_LITERAL(4, 41, 15), // "onBranchesReady"
QT_MOC_LITERAL(5, 57, 8), // "branches"
QT_MOC_LITERAL(6, 66, 21), // "onFetchBranchesFailed"
QT_MOC_LITERAL(7, 88, 12) // "errorMessage"

    },
    "RemoteRepositoryDialog\0onUrlChanged\0"
    "\0url\0onBranchesReady\0branches\0"
    "onFetchBranchesFailed\0errorMessage"
};
#undef QT_MOC_LITERAL

static const uint qt_meta_data_RemoteRepositoryDialog[] = {

 // content:
       8,       // revision
       0,       // classname
       0,    0, // classinfo
       3,   14, // methods
       0,    0, // properties
       0,    0, // enums/sets
       0,    0, // constructors
       0,       // flags
       0,       // signalCount

 // slots: name, argc, parameters, tag, flags
       1,    1,   29,    2, 0x08 /* Private */,
       4,    1,   32,    2, 0x08 /* Private */,
       6,    1,   35,    2, 0x08 /* Private */,

 // slots: parameters
    QMetaType::Void, QMetaType::QString,    3,
    QMetaType::Void, QMetaType::QStringList,    5,
    QMetaType::Void, QMetaType::QString,    7,

       0        // eod
};

void RemoteRepositoryDialog::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    if (_c == QMetaObject::InvokeMetaMethod) {
        auto *_t = static_cast<RemoteRepositoryDialog *>(_o);
        Q_UNUSED(_t)
        switch (_id) {
        case 0: _t->onUrlChanged((*reinterpret_cast< const QString(*)>(_a[1]))); break;
        case 1: _t->onBranchesReady((*reinterpret_cast< const QStringList(*)>(_a[1]))); break;
        case 2: _t->onFetchBranchesFailed((*reinterpret_cast< const QString(*)>(_a[1]))); break;
        default: ;
        }
    }
}

QT_INIT_METAOBJECT const QMetaObject RemoteRepositoryDialog::staticMetaObject = { {
    &QDialog::staticMetaObject,
    qt_meta_stringdata_RemoteRepositoryDialog.data,
    qt_meta_data_RemoteRepositoryDialog,
    qt_static_metacall,
    nullptr,
    nullptr
} };


const QMetaObject *RemoteRepositoryDialog::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *RemoteRepositoryDialog::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_meta_stringdata_RemoteRepositoryDialog.stringdata0))
        return static_cast<void*>(this);
    return QDialog::qt_metacast(_clname);
}

int RemoteRepositoryDialog::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QDialog::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 3)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 3;
    } else if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 3)
            *reinterpret_cast<int*>(_a[0]) = -1;
        _id -= 3;
    }
    return _id;
}
QT_WARNING_POP
QT_END_MOC_NAMESPACE
