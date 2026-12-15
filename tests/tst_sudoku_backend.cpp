#include <QtTest>
#include <QSignalSpy>
#include "sudoku_backend.h"

class TestSudokuBackend : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void testInitialState();
    void testErrorDetectionAndSignals();
    void testClearBoard();
    void testClearResetsCandidatesImmediately();
    void testClearResetsErrorsAtomically();
    void testSetCellEmitsDataChangedForPeers();
    void testVisualizationRolesAndTargetCandidates();
    void testSolveWithoutVisualizationUpdatesBoard();
};

void TestSudokuBackend::initTestCase()
{
    qRegisterMetaType<StepInfo>("StepInfo");
}

void TestSudokuBackend::testInitialState()
{
    SudokuBackend backend;

    QCOMPARE(backend.rowCount(), 81);
    QCOMPARE(backend.hasErrors(), false);
    QCOMPARE(backend.isBusy(), false);

    // 초기 빈 보드는 모든 셀이 0이어야 함
    for (int i{0}; i < 81; ++i) {
        QModelIndex idx = backend.index(i, 0);
        QCOMPARE(backend.data(idx, SudokuBackend::ValueRole).toInt(), 0);
        QCOMPARE(backend.data(idx, SudokuBackend::ErrorRole).toBool(), false);

        // 빈 보드의 후보는 1~9 전체여야 함
        QVariantList cands = backend.data(idx, SudokuBackend::CandidatesRole).toList();
        QCOMPARE(cands.size(), 9);
    }
}

void TestSudokuBackend::testErrorDetectionAndSignals()
{
    SudokuBackend backend;
    QSignalSpy errorSignalSpy(&backend, &SudokuBackend::hasErrorsChanged);


    // 1. (0, 0)에 5를 넣음 -> 정상
    backend.setCell(0, 5);
    QCOMPARE(backend.hasErrors(), false);
    QCOMPARE(errorSignalSpy.count(), 0);

    // 2. 같은 행인 (0, 3)에도 5를 넣음 -> 중복 에러 발생
    backend.setCell(3, 5);
    QCOMPARE(backend.hasErrors(), true);
    QCOMPARE(errorSignalSpy.count(), 1); // hasErrorsChanged 시그널 방출 확인

    // 두 셀 모두 ErrorRole이 true인지 검증
    QCOMPARE(backend.data(backend.index(0, 0), SudokuBackend::ErrorRole).toBool(), true);
    QCOMPARE(backend.data(backend.index(3, 0), SudokuBackend::ErrorRole).toBool(), true);

    // 3. 중복된 (0, 3)을 0으로 지우면 -> 에러 해소
    backend.setCell(3, 0);
    QCOMPARE(backend.hasErrors(), false);
    QCOMPARE(errorSignalSpy.count(), 2);
    QCOMPARE(backend.data(backend.index(0, 0), SudokuBackend::ErrorRole).toBool(), false);
}

void TestSudokuBackend::testClearBoard()
{
    SudokuBackend backend;
    backend.setCell(0, 5);
    backend.setCell(1, 5); // 에러 상태 만듦
    QCOMPARE(backend.hasErrors(), true);

    // 시각화 타겟 상태 주입 후 clear()가 이를 함께 초기화하는지 검증
    QVector<QVector<int>> stepBoard(9, QVector<int>(9, 0));
    stepBoard[0][0] = 5;
    StepInfo btInfo{stepBoard, 0, 1, {4, 7}, StepState::Backtracking, 4, QStringLiteral("Backtracking")};
    QMetaObject::invokeMethod(&backend, "handleStepUpdate", Qt::DirectConnection, Q_ARG(StepInfo, btInfo));
    QCOMPARE(backend.stepState(), static_cast<int>(StepState::Backtracking));

    QSignalSpy stepSpy(&backend, &SudokuBackend::stepInfoChanged);
    QSignalSpy errorSpy(&backend, &SudokuBackend::hasErrorsChanged);
    QSignalSpy msgSpy(&backend, &SudokuBackend::statusMessageChanged);

    backend.clear();

    QCOMPARE(backend.hasErrors(), false);
    QCOMPARE(backend.stepState(), static_cast<int>(StepState::None));
    QCOMPARE(backend.targetRow(), -1);
    QCOMPARE(backend.targetCol(), -1);
    QCOMPARE(backend.tryingValue(), 0);
    QVERIFY(backend.targetCandidates().isEmpty());
    QVERIFY(backend.statusMessage().isEmpty());
    QCOMPARE(stepSpy.count(), 1);
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(msgSpy.count(), 1);
    
    for (int i{0}; i < 81; ++i) {
        QCOMPARE(backend.data(backend.index(i, 0), SudokuBackend::ValueRole).toInt(), 0);
    }

    // 이미 초기화된 보드에서 clear() 재호출 시 상태 변화 시그널은 방출되지 않아야 함
    stepSpy.clear();
    errorSpy.clear();
    msgSpy.clear();
    backend.clear();
    QCOMPARE(stepSpy.count(), 0);
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(msgSpy.count(), 0);
}

void TestSudokuBackend::testClearResetsCandidatesImmediately() 
{
    SudokuBackend backend;

    // 일부 셀에 숫자를 채워 후보를 수축시킴
    backend.setCell(0, 5);
    backend.setCell(1, 3);

    // 1회 Clear 호출
    backend.clear();

    // 1회 클리어 직후 81개 셀의 후보가 9개(1~9 전체)로 즉시 복구되었는지 검증
    for (int i{0}; i < 81; ++i) {
        QVariantList cands = backend.data(backend.index(i, 0), SudokuBackend::CandidatesRole).toList();
        QCOMPARE(cands.size(), 9);
    }
}

void TestSudokuBackend::testClearResetsErrorsAtomically()
{
    SudokuBackend backend;

    // 1. 일부러 중복 숫자를 넣어 에러 상태를 만듦
    backend.setCell(0, 5);
    backend.setCell(1, 5);
    QCOMPARE(backend.hasErrors(), true);

    QSignalSpy dataChangedSpy(&backend, &SudokuBackend::dataChanged);

    // 2. QML 뷰가 데이터를 일어가는 그 찰나에 ErrorRole은 이미 false로 깨끗하게 리셋되어 있는지 스냅샷 검증
    bool errorFoundDuringReset{false};
    QObject::connect(&backend, &QAbstractItemModel::modelReset, [&]() {
        for (int i{0}; i < 81; ++i) {
            if (backend.data(backend.index(i, 0), SudokuBackend::ErrorRole).toBool()) {
                errorFoundDuringReset = true;
            }
        }
    });

    // 3. Clear() 실행
    backend.clear();

    // 4. 뷰가 읽는 순간에 이전 에러가 1개도 남아있지 않았어야 함
    QVERIFY(!errorFoundDuringReset);
    QCOMPARE(backend.hasErrors(), false);

    // 리셋 완료 후 뒤늦게 발생하는 불필요한 dataChanged({ErrorRole}) 시그널이 0회여야 함
    QCOMPARE(dataChangedSpy.count(), 0);
}

void TestSudokuBackend::testSetCellEmitsDataChangedForPeers()
{
    SudokuBackend backend;
    QSignalSpy dataChangedSpy(&backend, &SudokuBackend::dataChanged);

    // 1. (0, 0)에 5 입력 -> 피어 셀 후보에서 5 제거 검증
    backend.setCell(0, 5);

    // 적어도 자기 자신 + 피어 셀들(총 21회)만큼 dataChanged가 방출되었는지 검증
    QVERIFY(dataChangedSpy.count() >= 21);

    // 같은 행인 (0, 1) 인덱스 1번 셀의 후보에서 5가 빠졌는지 검증
    QVariantList peerCands = backend.data(backend.index(1, 0), SudokuBackend::CandidatesRole).toList();
    QVERIFY(!peerCands.contains(5));
    QCOMPARE(peerCands.size(), 8);

    // 같은 3x3 박스인 (1, 1) 인덱스 10번 셀의 후보에서도 5가 빠졌는지 검증
    QVariantList boxPeerCands = backend.data(backend.index(10, 0), SudokuBackend::CandidatesRole).toList();
    QVERIFY(!boxPeerCands.contains(5));
    QCOMPARE(boxPeerCands.size(), 8);

    // 2. (0, 0)을 0으로 초기화 -> 피어 셀 후보에 5 복원 검증
    dataChangedSpy.clear();
    backend.setCell(0, 0);
    QVERIFY(dataChangedSpy.count() >= 21);

    peerCands = backend.data(backend.index(1, 0), SudokuBackend::CandidatesRole).toList();
    QVERIFY(peerCands.contains(5));
    QCOMPARE(peerCands.size(), 9);
}

void TestSudokuBackend::testVisualizationRolesAndTargetCandidates()
{
    SudokuBackend backend;
    backend.setVisualize(true);
    backend.setCell(0, 5); // index 0 = (0, 0) 초기 숫자
    QCOMPARE(backend.data(backend.index(0, 0), SudokuBackend::IsGivenRole).toBool(), true);
    QCOMPARE(backend.data(backend.index(1, 0), SudokuBackend::IsGivenRole).toBool(), false);

    QSignalSpy stepSpy(&backend, &SudokuBackend::stepInfoChanged);
    QVector<QVector<int>> stepBoard(9, QVector<int>(9, 0));
    stepBoard[0][0] = 5;
    stepBoard[0][1] = 3; // (0, 1)에 3 대입 시도

    StepInfo tryingInfo{stepBoard, 0, 1, {3, 4}, StepState::Trying, 3, QStringLiteral("Trying 3")};
    QMetaObject::invokeMethod(&backend, "handleStepUpdate", Qt::DirectConnection, Q_ARG(StepInfo, tryingInfo));

    QCOMPARE(stepSpy.count(), 1);
    QCOMPARE(backend.stepState(), static_cast<int>(StepState::Trying));
    QCOMPARE(backend.targetRow(), 0);
    QCOMPARE(backend.targetCol(), 1);
    QCOMPARE(backend.tryingValue(), 3);

    // 타겟 셀은 값이 채워져도 후보 목록을 유지하고, 같은 행 빈 셀 (0, 2)에서는 3이 제외되어야 함
    QVariantList targetCands = backend.data(backend.index(1, 0), SudokuBackend::CandidatesRole).toList();
    QCOMPARE(targetCands, QVariantList({3, 4}));
    QVariantList peerCands = backend.data(backend.index(2, 0), SudokuBackend::CandidatesRole).toList();
    QVERIFY(!peerCands.contains(3));
    QCOMPARE(backend.data(backend.index(1, 0), SudokuBackend::StepStateRole).toInt(), static_cast<int>(StepState::Trying));
    QCOMPARE(backend.data(backend.index(1, 0), SudokuBackend::TryingValueRole).toInt(), 3);
    QCOMPARE(backend.data(backend.index(2, 0), SudokuBackend::StepStateRole).toInt(), static_cast<int>(StepState::None));

    // Backtracking / Randomly처럼 candidates가 비어 전달된 Trying 스텝에서도 타겟 후보가 복원되어야 함
    StepInfo btAlgoInfo{stepBoard, 0, 1, {}, StepState::Trying, 3};
    QMetaObject::invokeMethod(&backend, "handleStepUpdate", Qt::DirectConnection, Q_ARG(StepInfo, btAlgoInfo));

    QVariantList inferredCands = backend.targetCandidates();
    QVERIFY(inferredCands.contains(3)); // 현재 시도 중인 숫자 3 포함
    QVERIFY(!inferredCands.contains(5)); // 같은 행 (0, 0)의 숫자 5 제외
    QCOMPARE(backend.data(backend.index(1, 0), SudokuBackend::CandidatesRole).toList(), inferredCands);
}

void TestSudokuBackend::testSolveWithoutVisualizationUpdatesBoard()
{
    SudokuBackend backend;
    backend.setVisualize(false);
    backend.setCell(0, 5); // 간단한 초기 단서

    QSignalSpy finishedSpy(&backend, &SudokuBackend::solveFinished);
    backend.solve();

    QTRY_COMPARE(finishedSpy.count(), 1);
    QCOMPARE(finishedSpy.takeFirst().at(0).toInt(), 0); // 0 == Success

    // 비시각화 풀이 후에도 81개 셀 모두 1~9 유효 숫자로 채워져야 함
    QCOMPARE(backend.data(backend.index(0, 0), SudokuBackend::ValueRole).toInt(), 5);
    for (int i{0}; i < 81; ++i) {
        const int val = backend.data(backend.index(i, 0), SudokuBackend::ValueRole).toInt();
        QVERIFY2(val >= 1 && val <= 9, qPrintable(QStringLiteral("Cell %1 remained empty after solve").arg(i)));
    }
    QVERIFY(!backend.hasErrors());
}

QTEST_GUILESS_MAIN(TestSudokuBackend)
#include "tst_sudoku_backend.moc"
