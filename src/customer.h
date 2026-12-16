#pragma once

#include <QDate>
#include <QJsonObject>
#include <QList>
#include <QString>

// 고객 한 명의 정보
struct Customer
{
    enum class Grade { Normal, Vip, Dormant };

    int id = -1;
    QString name;
    QString phone;
    QString email;
    QString memo;
    Grade grade = Grade::Normal;
    QDate joinDate;   // 가입일
    QDate lastVisit;  // 최근 방문일 (없으면 invalid)

    QJsonObject toJson() const;
    static Customer fromJson(const QJsonObject &obj);

    // 등급 ↔ 문자열 변환
    static QList<Grade> allGrades();
    static QString gradeKey(Grade grade);     // 저장용: "normal", "vip", "dormant"
    static QString gradeLabel(Grade grade);   // 화면용: "일반", "VIP", "휴면"
    static Grade gradeFromText(const QString &text, bool *ok = nullptr); // key/label 모두 허용
};
