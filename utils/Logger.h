#pragma once
#include <QDebug>
#include <QString>
#include <QDateTime>

#define LOG_INFO(msg) qDebug() << "[" << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz") << "][INFO] " << __FILE__ << ":" << __LINE__ << " " << msg

#define LOG_WARN(msg) qWarning() << "[" << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz") << "][WARN] " << __FILE__ << ":" << __LINE__ << " " << msg

#define LOG_ERROR(msg) qCritical() << "[" << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz") << "][ERROR] " << __FILE__ << ":" << __LINE__ << " " << msg