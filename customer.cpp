#include "customer.h"

QJsonObject Customer::toJson() const
{
    return {
        {"id", id},
        {"name", name},
        {"phone", phone},
        {"email", email},
        {"memo", memo},
        {"grade", gradeKey(grade)},
        {"joinDate", joinDate.isValid() ? joinDate.toString(Qt::ISODate) : QString()},
        {"lastVisit", lastVisit.isValid() ? lastVisit.toString(Qt::ISODate) : QString()},
    };
}

Customer Customer::fromJson(const QJsonObject &obj)
{
    Customer c;
    c.id = obj.value("id").toInt(-1);
    c.name = obj.value("name").toString();
    c.phone = obj.value("phone").toString();
    c.email = obj.value("email").toString();
    c.memo = obj.value("memo").toString();
    c.grade = gradeFromText(obj.value("grade").toString());
    c.joinDate = QDate::fromString(obj.value("joinDate").toString(), Qt::ISODate);
    c.lastVisit = QDate::fromString(obj.value("lastVisit").toString(), Qt::ISODate);
    return c;
}

QList<Customer::Grade> Customer::allGrades()
{
    return {Grade::Normal, Grade::Vip, Grade::Dormant};
}

QString Customer::gradeKey(Grade grade)
{
    switch (grade) {
    case Grade::Vip:
        return "vip";
    case Grade::Dormant:
        return "dormant";
    case Grade::Normal:
        break;
    }
    return "normal";
}

QString Customer::gradeLabel(Grade grade)
{
    switch (grade) {
    case Grade::Vip:
        return "VIP";
    case Grade::Dormant:
        return "휴면";
    case Grade::Normal:
        break;
    }
    return "일반";
}

Customer::Grade Customer::gradeFromText(const QString &text, bool *ok)
{
    const QString t = text.trimmed();
    for (const Grade g : allGrades()) {
        if (t.compare(gradeKey(g), Qt::CaseInsensitive) == 0
            || t.compare(gradeLabel(g), Qt::CaseInsensitive) == 0) {
            if (ok)
                *ok = true;
            return g;
        }
    }
    if (ok)
        *ok = false;
    return Grade::Normal;
}
