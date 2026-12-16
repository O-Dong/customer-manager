#include "mainwindow.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDir>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTableWidget>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

#include <limits>

namespace {

enum Column { NameCol, GradeCol, PhoneCol, EmailCol, JoinCol, VisitCol, MemoCol, ColumnCount };

constexpr int IdRole = Qt::UserRole;        // 행 → 고객 id
constexpr int SortRole = Qt::UserRole + 1;  // 정렬용 값 (등급 순서, 날짜)

QString dataFilePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + "/customers.json";
}

// QDateEdit은 빈 값을 못 가지므로 최소 날짜를 "없음"으로 사용
QDate noDate()
{
    return QDate(2000, 1, 1);
}

QString dateText(const QDate &date)
{
    return date.isValid() ? date.toString("yyyy-MM-dd") : "-";
}

qint64 dateSortKey(const QDate &date)
{
    return date.isValid() ? date.toJulianDay() : std::numeric_limits<qint64>::min();
}

// 표시 텍스트가 아니라 SortRole 값으로 정렬하는 셀 (등급·날짜 컬럼용)
class SortItem : public QTableWidgetItem
{
public:
    SortItem(const QString &text, qint64 sortKey)
        : QTableWidgetItem(text)
    {
        setData(SortRole, sortKey);
    }

    bool operator<(const QTableWidgetItem &other) const override
    {
        return data(SortRole).toLongLong() < other.data(SortRole).toLongLong();
    }
};

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_store(dataFilePath())
{
    setupActions();
    setupCentral();
    setupMenus();
    setupToolBar();

    m_statsLabel = new QLabel;
    statusBar()->addPermanentWidget(m_statsLabel);

    if (!m_store.load())
        showMessage(QMessageBox::Warning, "불러오기 실패", m_store.errorString());

    clearForm();
    refreshTable();
}

// ───────────────────────── UI 구성 ─────────────────────────

void MainWindow::setupActions()
{
    auto make = [this](const QString &icon, const QString &text, const QKeySequence &key) {
        auto *action = new QAction(QIcon(icon), text, this);
        action->setShortcut(key);
        action->setToolTip(QString("%1 (%2)").arg(text, key.toString(QKeySequence::NativeText)));
        return action;
    };

    m_newAct = make(":/icons/new.png", "새로 입력", QKeySequence::New);
    m_addAct = make(":/icons/add.png", "추가", QKeySequence(Qt::CTRL | Qt::Key_Return));
    m_updateAct = make(":/icons/edit.png", "수정", QKeySequence::Save);
    m_deleteAct = make(":/icons/delete.png", "삭제", QKeySequence::Delete);
    m_importAct = make(":/icons/import.png", "CSV 가져오기", QKeySequence(Qt::CTRL | Qt::Key_I));
    m_exportAct = make(":/icons/export.png", "CSV 내보내기", QKeySequence(Qt::CTRL | Qt::Key_E));

    m_findAct = new QAction("검색창으로 이동", this);
    m_findAct->setShortcut(QKeySequence::Find);

    connect(m_newAct, &QAction::triggered, this, &MainWindow::clearForm);
    connect(m_addAct, &QAction::triggered, this, &MainWindow::onAdd);
    connect(m_updateAct, &QAction::triggered, this, &MainWindow::onUpdate);
    connect(m_deleteAct, &QAction::triggered, this, &MainWindow::onDelete);
    connect(m_importAct, &QAction::triggered, this, &MainWindow::onImport);
    connect(m_exportAct, &QAction::triggered, this, &MainWindow::onExport);
    connect(m_findAct, &QAction::triggered, this, [this] {
        m_searchEdit->setFocus();
        m_searchEdit->selectAll();
    });
}

void MainWindow::setupCentral()
{
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    // ── 검색 / 필터 ──
    auto *filterBox = new QGroupBox("검색 / 필터");
    auto *filterRow = new QHBoxLayout(filterBox);

    m_searchEdit = new QLineEdit;
    m_searchEdit->setPlaceholderText("이름, 전화번호, 이메일, 메모로 검색  (Ctrl+F)");
    m_searchEdit->setClearButtonEnabled(true);

    m_gradeFilter = new QComboBox;
    m_gradeFilter->addItem("전체 등급", -1);
    for (const auto grade : Customer::allGrades())
        m_gradeFilter->addItem(Customer::gradeLabel(grade), static_cast<int>(grade));

    m_dateFilterCheck = new QCheckBox("가입일");
    m_fromDate = new QDateEdit(QDate::currentDate().addYears(-1));
    m_toDate = new QDateEdit(QDate::currentDate());
    for (QDateEdit *edit : {m_fromDate, m_toDate}) {
        edit->setCalendarPopup(true);
        edit->setDisplayFormat("yyyy-MM-dd");
        edit->setEnabled(false);
        edit->setMinimumWidth(130);
    }

    filterRow->addWidget(m_searchEdit, 1);
    filterRow->addSpacing(8);
    filterRow->addWidget(m_gradeFilter);
    filterRow->addSpacing(8);
    filterRow->addWidget(m_dateFilterCheck);
    filterRow->addWidget(m_fromDate);
    filterRow->addWidget(new QLabel("~"));
    filterRow->addWidget(m_toDate);
    root->addWidget(filterBox);

    // ── 고객 목록 ──
    m_table = new QTableWidget(0, ColumnCount);
    m_table->setHorizontalHeaderLabels({"이름", "등급", "전화번호", "이메일", "가입일", "최근 방문", "메모"});
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(true);
    m_table->setSortingEnabled(true);
    m_table->sortByColumn(NameCol, Qt::AscendingOrder);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setToolTip("헤더를 클릭하면 정렬됩니다");
    m_table->setColumnWidth(NameCol, 110);
    m_table->setColumnWidth(GradeCol, 70);
    m_table->setColumnWidth(PhoneCol, 130);
    m_table->setColumnWidth(EmailCol, 190);
    m_table->setColumnWidth(JoinCol, 100);
    m_table->setColumnWidth(VisitCol, 100);
    root->addWidget(m_table, 1);

    // ── 입력 폼 ──
    auto *formBox = new QGroupBox("고객 정보");
    auto *grid = new QGridLayout(formBox);
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(8);

    m_nameEdit = new QLineEdit;
    m_phoneEdit = new QLineEdit;
    m_phoneEdit->setPlaceholderText("010-1234-5678");
    m_emailEdit = new QLineEdit;
    m_emailEdit->setPlaceholderText("선택 입력");
    m_memoEdit = new QLineEdit;
    m_memoEdit->setPlaceholderText("선택 입력");

    m_gradeCombo = new QComboBox;
    for (const auto grade : Customer::allGrades())
        m_gradeCombo->addItem(Customer::gradeLabel(grade), static_cast<int>(grade));

    m_joinDateEdit = new QDateEdit;
    m_joinDateEdit->setCalendarPopup(true);
    m_joinDateEdit->setDisplayFormat("yyyy-MM-dd");

    m_lastVisitEdit = new QDateEdit;
    m_lastVisitEdit->setCalendarPopup(true);
    m_lastVisitEdit->setDisplayFormat("yyyy-MM-dd");
    m_lastVisitEdit->setMinimumDate(noDate());
    m_lastVisitEdit->setSpecialValueText("없음");

    auto *todayButton = new QToolButton;
    todayButton->setText("오늘");
    todayButton->setToolTip("최근 방문일을 오늘로");
    connect(todayButton, &QToolButton::clicked, this,
            [this] { m_lastVisitEdit->setDate(QDate::currentDate()); });

    auto *visitRow = new QHBoxLayout;
    visitRow->setContentsMargins(0, 0, 0, 0);
    visitRow->addWidget(m_lastVisitEdit, 1);
    visitRow->addWidget(todayButton);

    grid->addWidget(new QLabel("이름 *"), 0, 0);
    grid->addWidget(m_nameEdit, 0, 1);
    grid->addWidget(new QLabel("전화번호 *"), 0, 2);
    grid->addWidget(m_phoneEdit, 0, 3);
    grid->addWidget(new QLabel("이메일"), 1, 0);
    grid->addWidget(m_emailEdit, 1, 1);
    grid->addWidget(new QLabel("등급"), 1, 2);
    grid->addWidget(m_gradeCombo, 1, 3);
    grid->addWidget(new QLabel("가입일 *"), 2, 0);
    grid->addWidget(m_joinDateEdit, 2, 1);
    grid->addWidget(new QLabel("최근 방문"), 2, 2);
    grid->addLayout(visitRow, 2, 3);
    grid->addWidget(new QLabel("메모"), 3, 0);
    grid->addWidget(m_memoEdit, 3, 1, 1, 3);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);

    // 폼 하단 버튼: 툴바와 같은 QAction을 써서 활성/비활성이 자동으로 맞춰짐
    auto *buttonRow = new QHBoxLayout;
    buttonRow->addStretch();
    for (QAction *action : {m_newAct, m_addAct, m_updateAct, m_deleteAct}) {
        auto *button = new QToolButton;
        button->setDefaultAction(action);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        buttonRow->addWidget(button);
    }
    grid->addLayout(buttonRow, 4, 0, 1, 4);
    root->addWidget(formBox);

    setCentralWidget(central);
    setWindowTitle("고객 관리 프로그램");
    setWindowIcon(QIcon(":/icons/app.png"));
    resize(1000, 700);

    connect(m_searchEdit, &QLineEdit::textChanged, this, &MainWindow::refreshTable);
    connect(m_gradeFilter, &QComboBox::currentIndexChanged, this, &MainWindow::refreshTable);
    connect(m_dateFilterCheck, &QCheckBox::toggled, this, [this](bool on) {
        m_fromDate->setEnabled(on);
        m_toDate->setEnabled(on);
        refreshTable();
    });
    connect(m_fromDate, &QDateEdit::dateChanged, this, &MainWindow::refreshTable);
    connect(m_toDate, &QDateEdit::dateChanged, this, &MainWindow::refreshTable);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &MainWindow::onSelectionChanged);
}

void MainWindow::setupMenus()
{
    QMenu *fileMenu = menuBar()->addMenu("파일(&F)");
    fileMenu->addAction(m_importAct);
    fileMenu->addAction(m_exportAct);
    fileMenu->addSeparator();
    QAction *quitAct = fileMenu->addAction("종료");
    quitAct->setShortcut(QKeySequence::Quit);
    connect(quitAct, &QAction::triggered, this, &QWidget::close);

    QMenu *editMenu = menuBar()->addMenu("편집(&E)");
    editMenu->addAction(m_newAct);
    editMenu->addAction(m_addAct);
    editMenu->addAction(m_updateAct);
    editMenu->addAction(m_deleteAct);

    QMenu *viewMenu = menuBar()->addMenu("보기(&V)");
    viewMenu->addAction(m_findAct);
    QAction *resetAct = viewMenu->addAction("필터 초기화");
    connect(resetAct, &QAction::triggered, this, &MainWindow::resetFilters);

    QMenu *helpMenu = menuBar()->addMenu("도움말(&H)");
    QAction *aboutAct = helpMenu->addAction("프로그램 정보");
    connect(aboutAct, &QAction::triggered, this, &MainWindow::onAbout);
}

void MainWindow::setupToolBar()
{
    QToolBar *toolBar = addToolBar("도구");
    toolBar->setMovable(false);
    toolBar->setIconSize(QSize(20, 20));
    toolBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toolBar->addAction(m_newAct);
    toolBar->addAction(m_addAct);
    toolBar->addAction(m_updateAct);
    toolBar->addAction(m_deleteAct);
    toolBar->addSeparator();
    toolBar->addAction(m_importAct);
    toolBar->addAction(m_exportAct);
}

// ───────────────────────── 목록 ─────────────────────────

CustomerFilter MainWindow::currentFilter() const
{
    CustomerFilter filter;
    filter.keyword = m_searchEdit->text();

    const int grade = m_gradeFilter->currentData().toInt();
    if (grade >= 0)
        filter.grade = static_cast<Customer::Grade>(grade);

    if (m_dateFilterCheck->isChecked()) {
        filter.joinFrom = m_fromDate->date();
        filter.joinTo = m_toDate->date();
    }
    return filter;
}

void MainWindow::refreshTable()
{
    const QList<Customer> list = m_store.filter(currentFilter());

    {
        // 목록을 다시 채우는 동안 선택 변경 시그널·자동 정렬 중지
        const QSignalBlocker blocker(m_table);
        m_table->setSortingEnabled(false);
        m_table->clearSelection();
        m_table->setRowCount(0);
        m_table->setRowCount(list.size());

        for (int row = 0; row < list.size(); ++row) {
            const Customer &c = list.at(row);

            auto *nameItem = new QTableWidgetItem(c.name);
            nameItem->setData(IdRole, c.id);
            m_table->setItem(row, NameCol, nameItem);
            m_table->setItem(row, GradeCol, new SortItem(Customer::gradeLabel(c.grade),
                                                         static_cast<int>(c.grade)));
            m_table->setItem(row, PhoneCol, new QTableWidgetItem(c.phone));
            m_table->setItem(row, EmailCol, new QTableWidgetItem(c.email));
            m_table->setItem(row, JoinCol, new SortItem(dateText(c.joinDate), dateSortKey(c.joinDate)));
            m_table->setItem(row, VisitCol, new SortItem(dateText(c.lastVisit), dateSortKey(c.lastVisit)));
            m_table->setItem(row, MemoCol, new QTableWidgetItem(c.memo));
            styleRow(row, c.grade);
        }

        m_table->setSortingEnabled(true); // 현재 정렬 기준으로 다시 정렬

        // 정렬 후 위치에서 선택 복원
        bool selectedVisible = false;
        for (int row = 0; row < m_table->rowCount(); ++row) {
            if (m_table->item(row, NameCol)->data(IdRole).toInt() == m_selectedId) {
                m_table->selectRow(row);
                selectedVisible = true;
                break;
            }
        }
        if (!selectedVisible)
            m_selectedId = -1;
    }

    updateActions();
    updateStats(list.size());
}

void MainWindow::styleRow(int row, Customer::Grade grade)
{
    for (int col = 0; col < ColumnCount; ++col) {
        QTableWidgetItem *item = m_table->item(row, col);
        if (grade == Customer::Grade::Vip) {
            item->setBackground(QColor("#FFF4D6"));
            if (col == GradeCol) {
                QFont font = item->font();
                font.setBold(true);
                item->setFont(font);
                item->setForeground(QColor("#B7791F"));
            }
        } else if (grade == Customer::Grade::Dormant) {
            item->setForeground(QColor("#9AA0A6"));
        }
    }
}

void MainWindow::updateStats(int shownCount)
{
    m_statsLabel->setText(QString("전체 %1명   |   일반 %2 · VIP %3 · 휴면 %4   |   표시 %5명")
                              .arg(m_store.all().size())
                              .arg(m_store.countByGrade(Customer::Grade::Normal))
                              .arg(m_store.countByGrade(Customer::Grade::Vip))
                              .arg(m_store.countByGrade(Customer::Grade::Dormant))
                              .arg(shownCount));
}

void MainWindow::resetFilters()
{
    m_searchEdit->clear();
    m_gradeFilter->setCurrentIndex(0);
    m_dateFilterCheck->setChecked(false);
    refreshTable();
}

// ───────────────────────── 폼 ─────────────────────────

void MainWindow::onSelectionChanged()
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
        m_selectedId = -1;
        updateActions();
        return;
    }

    const int id = m_table->item(rows.first().row(), NameCol)->data(IdRole).toInt();
    const Customer *c = m_store.find(id);
    if (!c)
        return;

    m_selectedId = id;
    fillForm(*c);
    updateActions();
}

void MainWindow::fillForm(const Customer &c)
{
    m_nameEdit->setText(c.name);
    m_phoneEdit->setText(c.phone);
    m_emailEdit->setText(c.email);
    m_memoEdit->setText(c.memo);
    m_gradeCombo->setCurrentIndex(m_gradeCombo->findData(static_cast<int>(c.grade)));
    m_joinDateEdit->setDate(c.joinDate.isValid() ? c.joinDate : QDate::currentDate());
    m_lastVisitEdit->setDate(c.lastVisit.isValid() ? c.lastVisit : noDate());
}

Customer MainWindow::readForm() const
{
    Customer c;
    c.id = m_selectedId;
    c.name = m_nameEdit->text().trimmed();
    c.phone = m_phoneEdit->text().trimmed();
    c.email = m_emailEdit->text().trimmed();
    c.memo = m_memoEdit->text().trimmed();
    c.grade = static_cast<Customer::Grade>(m_gradeCombo->currentData().toInt());
    c.joinDate = m_joinDateEdit->date();
    const QDate visit = m_lastVisitEdit->date();
    c.lastVisit = (visit == noDate()) ? QDate() : visit;
    return c;
}

void MainWindow::clearForm()
{
    m_table->clearSelection(); // onSelectionChanged → m_selectedId = -1
    m_selectedId = -1;
    m_nameEdit->clear();
    m_phoneEdit->clear();
    m_emailEdit->clear();
    m_memoEdit->clear();
    m_gradeCombo->setCurrentIndex(0);
    m_joinDateEdit->setDate(QDate::currentDate());
    m_lastVisitEdit->setDate(noDate());
    m_nameEdit->setFocus();
    updateActions();
}

void MainWindow::updateActions()
{
    const bool selected = m_selectedId >= 0;
    m_updateAct->setEnabled(selected);
    m_deleteAct->setEnabled(selected);
}

// ───────────────────────── CRUD ─────────────────────────

void MainWindow::onAdd()
{
    const Customer c = readForm();
    const QString error = CustomerStore::validate(c);
    if (!error.isEmpty()) {
        showMessage(QMessageBox::Warning, "입력 오류", error);
        return;
    }
    if (m_store.hasPhone(c.phone)) {
        showMessage(QMessageBox::Warning, "중복", "이미 등록된 전화번호입니다.");
        return;
    }

    m_store.add(c);
    if (!persist())
        return;

    clearForm();
    refreshTable();
    statusBar()->showMessage(QString("'%1' 고객을 추가했습니다.").arg(c.name), 3000);
}

void MainWindow::onUpdate()
{
    if (m_selectedId < 0)
        return;

    const Customer c = readForm();
    const QString error = CustomerStore::validate(c);
    if (!error.isEmpty()) {
        showMessage(QMessageBox::Warning, "입력 오류", error);
        return;
    }
    if (m_store.hasPhone(c.phone, c.id)) {
        showMessage(QMessageBox::Warning, "중복", "다른 고객이 이미 사용 중인 전화번호입니다.");
        return;
    }

    m_store.update(c);
    if (!persist())
        return;

    refreshTable();
    statusBar()->showMessage(QString("'%1' 고객 정보를 수정했습니다.").arg(c.name), 3000);
}

void MainWindow::onDelete()
{
    const Customer *c = m_store.find(m_selectedId);
    if (!c)
        return;

    const int id = c->id;
    const QString name = c->name;

    // exec() 대신 open() + 시그널: 웹(WASM)에서도 동작하는 비동기 확인창
    auto *box = new QMessageBox(QMessageBox::Question, "삭제 확인",
                                QString("'%1' 고객을 삭제할까요?\n삭제한 정보는 되돌릴 수 없습니다.").arg(name),
                                QMessageBox::Yes | QMessageBox::No, this);
    box->setDefaultButton(QMessageBox::No);
    box->setAttribute(Qt::WA_DeleteOnClose);
    connect(box, &QMessageBox::buttonClicked, this, [this, box, id, name](QAbstractButton *button) {
        if (box->standardButton(button) != QMessageBox::Yes)
            return;
        if (!m_store.remove(id) || !persist())
            return;
        clearForm();
        refreshTable();
        statusBar()->showMessage(QString("'%1' 고객을 삭제했습니다.").arg(name), 3000);
    });
    box->open();
}

bool MainWindow::persist()
{
    if (!m_store.save()) {
        showMessage(QMessageBox::Critical, "저장 실패", m_store.errorString());
        return false;
    }
    return true;
}

void MainWindow::showMessage(QMessageBox::Icon icon, const QString &title, const QString &text)
{
    // exec()를 쓰지 않는 안내창 (데스크톱·웹 공통)
    auto *box = new QMessageBox(icon, title, text, QMessageBox::Ok, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->open();
}

// ───────────────────────── CSV / 정보 ─────────────────────────
// getOpenFileContent / saveFileContent: 데스크톱에선 파일 대화상자,
// 웹에선 브라우저 업로드/다운로드로 동작

void MainWindow::onExport()
{
    QFileDialog::saveFileContent(m_store.exportCsvData(m_store.all()), "customers.csv");
    statusBar()->showMessage(QString("고객 %1명을 CSV로 내보냈습니다.").arg(m_store.all().size()), 5000);
}

void MainWindow::onImport()
{
    QFileDialog::getOpenFileContent("CSV 파일 (*.csv)", [this](const QString &fileName, const QByteArray &content) {
        if (fileName.isEmpty())
            return; // 취소

        const ImportResult result = m_store.importCsvData(content);
        if (result.added > 0 && !persist())
            return;

        refreshTable();

        QString text = QString("추가 %1명, 건너뜀 %2명").arg(result.added).arg(result.skipped);
        if (!result.messages.isEmpty()) {
            const QStringList shown = result.messages.mid(0, 10);
            text += "\n\n" + shown.join("\n");
            if (result.messages.size() > shown.size())
                text += QString("\n… 외 %1건").arg(result.messages.size() - shown.size());
        }
        showMessage(QMessageBox::Information, "가져오기 완료", text);
    });
}

void MainWindow::onAbout()
{
    showMessage(QMessageBox::Information, "프로그램 정보",
                QString("<h3>고객 관리 프로그램 v%1</h3>"
                        "<p>Qt %2 기반</p>"
                        "<p><b>단축키</b><br>"
                        "새로 입력: Ctrl+N<br>"
                        "추가: Ctrl+Enter<br>"
                        "수정: Ctrl+S<br>"
                        "삭제: Delete<br>"
                        "검색: Ctrl+F<br>"
                        "CSV 가져오기/내보내기: Ctrl+I / Ctrl+E</p>")
                    .arg(QApplication::applicationVersion(), qVersion()));
}
