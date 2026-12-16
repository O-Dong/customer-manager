#include <QTemporaryDir>
#include <QtTest>

#include "customerstore.h"

class TestCustomerStore : public QObject
{
    Q_OBJECT

private:
    static Customer sample(const QString &name, const QString &phone,
                           Customer::Grade grade = Customer::Grade::Normal)
    {
        Customer c;
        c.name = name;
        c.phone = phone;
        c.grade = grade;
        c.joinDate = QDate::currentDate().addDays(-30);
        return c;
    }

private slots:
    void create_assignsUniqueIds()
    {
        CustomerStore store("unused.json");
        const int a = store.add(sample("김철수", "010-1111-2222"));
        const int b = store.add(sample("이영희", "010-3333-4444"));
        QVERIFY(a != b);
        QCOMPARE(store.all().size(), 2);
        QCOMPARE(store.find(b)->name, QString("이영희"));
    }

    void update_changesFields()
    {
        CustomerStore store("unused.json");
        const int id = store.add(sample("김철수", "010-1111-2222"));
        Customer c = *store.find(id);
        c.name = "김철수2";
        c.grade = Customer::Grade::Vip;
        QVERIFY(store.update(c));
        QCOMPARE(store.find(id)->name, QString("김철수2"));
        QCOMPARE(store.find(id)->grade, Customer::Grade::Vip);
    }

    void delete_removesCustomer()
    {
        CustomerStore store("unused.json");
        const int id = store.add(sample("김철수", "010-1111-2222"));
        QVERIFY(store.remove(id));
        QVERIFY(!store.remove(id));
        QVERIFY(store.find(id) == nullptr);
    }

    void search_byKeywordGradeAndDate()
    {
        CustomerStore store("unused.json");
        store.add(sample("김철수", "010-1111-2222", Customer::Grade::Vip));
        store.add(sample("이영희", "010-3333-4444"));
        Customer old = sample("박민수", "010-5555-6666", Customer::Grade::Dormant);
        old.joinDate = QDate::currentDate().addYears(-3);
        store.add(old);

        CustomerFilter byName;
        byName.keyword = "영희";
        QCOMPARE(store.filter(byName).size(), 1);

        CustomerFilter byPhone;
        byPhone.keyword = "5555";
        QCOMPARE(store.filter(byPhone).first().name, QString("박민수"));

        CustomerFilter byGrade;
        byGrade.grade = Customer::Grade::Vip;
        QCOMPARE(store.filter(byGrade).size(), 1);

        CustomerFilter byDate;
        byDate.joinFrom = QDate::currentDate().addYears(-1);
        byDate.joinTo = QDate::currentDate();
        QCOMPARE(store.filter(byDate).size(), 2);

        QCOMPARE(store.countByGrade(Customer::Grade::Dormant), 1);
    }

    void validate_rules()
    {
        Customer ok = sample("김철수", "010-1111-2222");
        QVERIFY(CustomerStore::validate(ok).isEmpty());

        Customer noName = ok;
        noName.name = " ";
        QVERIFY(!CustomerStore::validate(noName).isEmpty());

        Customer badPhone = ok;
        badPhone.phone = "abc";
        QVERIFY(!CustomerStore::validate(badPhone).isEmpty());

        Customer badEmail = ok;
        badEmail.email = "not-an-email";
        QVERIFY(!CustomerStore::validate(badEmail).isEmpty());

        Customer future = ok;
        future.joinDate = QDate::currentDate().addDays(1);
        QVERIFY(!CustomerStore::validate(future).isEmpty());

        Customer visitBeforeJoin = ok;
        visitBeforeJoin.lastVisit = ok.joinDate.addDays(-1);
        QVERIFY(!CustomerStore::validate(visitBeforeJoin).isEmpty());
    }

    void duplicatePhone_ignoresHyphen()
    {
        CustomerStore store("unused.json");
        const int id = store.add(sample("김철수", "010-1111-2222"));
        QVERIFY(store.hasPhone("01011112222"));
        QVERIFY(!store.hasPhone("010-1111-2222", id)); // 본인 제외
    }

    void saveLoad_roundTrip()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("customers.json");

        CustomerStore store(path);
        Customer c = sample("김철수", "010-1111-2222", Customer::Grade::Vip);
        c.lastVisit = QDate::currentDate();
        c.memo = "메모, \"따옴표\"";
        store.add(c);
        QVERIFY(store.save());

        CustomerStore loaded(path);
        QVERIFY(loaded.load());
        QCOMPARE(loaded.all().size(), 1);
        const Customer &r = loaded.all().first();
        QCOMPARE(r.grade, Customer::Grade::Vip);
        QCOMPARE(r.joinDate, c.joinDate);
        QCOMPARE(r.lastVisit, c.lastVisit);
        QCOMPARE(r.memo, c.memo);

        // 다음 id가 이어서 부여되는지
        QVERIFY(loaded.add(sample("이영희", "010-3333-4444")) > r.id);
    }

    void csv_exportImportRoundTrip()
    {
        QTemporaryDir dir;
        const QString csv = dir.filePath("out.csv");

        CustomerStore src("unused.json");
        Customer c = sample("김철수", "010-1111-2222", Customer::Grade::Dormant);
        c.memo = "쉼표, 그리고 \"따옴표\"";
        src.add(c);
        src.add(sample("이영희", "010-3333-4444"));
        QVERIFY(src.exportCsv(csv, src.all()));

        CustomerStore dst("unused.json");
        ImportResult result;
        QVERIFY(dst.importCsv(csv, &result));
        QCOMPARE(result.added, 2);
        QCOMPARE(result.skipped, 0);
        QCOMPARE(dst.all().first().memo, c.memo);
        QCOMPARE(dst.all().first().grade, Customer::Grade::Dormant);

        // 같은 파일을 한 번 더 가져오면 전화번호 중복으로 전부 건너뜀
        QVERIFY(dst.importCsv(csv, &result));
        QCOMPARE(result.added, 0);
        QCOMPARE(result.skipped, 2);
    }
};

QTEST_APPLESS_MAIN(TestCustomerStore)
#include "tst_customerstore.moc"
