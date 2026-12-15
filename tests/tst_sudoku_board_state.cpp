#include <QtTest>
#include "sudoku_board_state.h"

class TestSudokuBoardState : public QObject
{
    Q_OBJECT

private slots:
    void testInitialStateAndBounds();
    void testSetCellPeerCandidatesAndGiven();
    void testRecalculateErrorsAndValidity();
    void testClearResetsAllState();
    void testApplyBoardSnapshotAndSyncGiven();
};

void TestSudokuBoardState::testInitialStateAndBounds()
{
    SudokuBoardState state;

    QCOMPARE(state.hasErrors(), false);
    QCOMPARE(state.isValidBoard(), true);

    for (int i{0}; i < 81; ++i) {
        QCOMPARE(state.value(i), 0);
        QCOMPARE(state.isError(i), false);
        QCOMPARE(state.isGiven(i), false);
        QCOMPARE(state.candidatesMask(i).count(), static_cast<size_t>(9));
    }

    // 범위 이탈 조회 방어
    QCOMPARE(state.value(-1), 0);
    QCOMPARE(state.value(81), 0);
    QCOMPARE(state.isError(-1), false);
    QCOMPARE(state.isError(81), false);
    QCOMPARE(state.isGiven(-1), false);
    QCOMPARE(state.isGiven(81), false);
    QVERIFY(state.candidatesMask(-1).none());
    QVERIFY(state.candidatesMask(81).none());

    // 범위 이탈 및 동일 값 변경 무시
    QVERIFY(!state.setCell(-1, 5).valueChanged);
    QVERIFY(!state.setCell(81, 5).valueChanged);
    QVERIFY(!state.setCell(0, -1).valueChanged);
    QVERIFY(!state.setCell(0, 10).valueChanged);

    const auto noOp = state.setCell(0, 0);
    QVERIFY(!noOp.valueChanged);
    QVERIFY(noOp.affectedPeers.none());
}

void TestSudokuBoardState::testSetCellPeerCandidatesAndGiven()
{
    SudokuBoardState state;

    // 1. (0, 0) = 5 입력
    const auto setRes = state.setCell(0, 5);
    QVERIFY(setRes.valueChanged);
    QCOMPARE(setRes.affectedPeers.count(), static_cast<size_t>(21)); // 자신(1) + 행(8) + 열(8) + 3x3박스 잔여(4)
    QCOMPARE(state.value(0), 5);
    QCOMPARE(state.isGiven(0), true);
    QVERIFY(state.candidatesMask(0).none()); // 채워진 셀은 후보 없음

    // 행(0, 1) = 1, 열(1, 0) = 9, 박스(1, 1) = 10 피어에서 숫자 5(비트 4) 제거 확인
    for (int peerIdx : {1, 9, 10}) {
        QVERIFY(setRes.affectedPeers.test(static_cast<size_t>(peerIdx)));
        QVERIFY(!state.candidatesMask(peerIdx).test(4));
        QCOMPARE(state.candidatesMask(peerIdx).count(), static_cast<size_t>(8));
    }

    // 비피어 (4, 4) = 40은 영향 없음
    QVERIFY(!setRes.affectedPeers.test(40));
    QVERIFY(state.candidatesMask(40).test(4));
    QCOMPARE(state.candidatesMask(40).count(), static_cast<size_t>(9));

    // 2. (0, 0) = 0 삭제 시 초기 숫자 해제 및 피어 후보 복원
    const auto clearRes = state.setCell(0, 0);
    QVERIFY(clearRes.valueChanged);
    QCOMPARE(clearRes.affectedPeers.count(), static_cast<size_t>(21));
    QCOMPARE(state.isGiven(0), false);
    QCOMPARE(state.candidatesMask(0).count(), static_cast<size_t>(9));

    for (int peerIdx : {1, 9, 10}) {
        QVERIFY(state.candidatesMask(peerIdx).test(4));
        QCOMPARE(state.candidatesMask(peerIdx).count(), static_cast<size_t>(9));
    }
}

void TestSudokuBoardState::testRecalculateErrorsAndValidity()
{
    SudokuBoardState state;

    // 1. 단일 입력은 유효
    state.setCell(0, 5);
    QCOMPARE(state.isValidBoard(), true);
    const auto err0 = state.recalculateErrors();
    QVERIFY(!err0.hasErrorsToggled);
    QVERIFY(err0.changedCells.none());

    // 2. 같은 행 (0, 3) = 3에 5 추가 -> 0, 3 충돌 발생
    state.setCell(3, 5);
    QCOMPARE(state.isValidBoard(), false);
    const auto err1 = state.recalculateErrors();
    QVERIFY(err1.hasErrorsToggled);
    QCOMPARE(state.hasErrors(), true);
    QCOMPARE(err1.changedCells.count(), static_cast<size_t>(2));
    QVERIFY(err1.changedCells.test(0));
    QVERIFY(err1.changedCells.test(3));
    QVERIFY(state.isError(0));
    QVERIFY(state.isError(3));

    // 3. 같은 박스 (1, 1) = 10에 5 추가 -> hasErrors 유지, 변경 셀은 10만
    state.setCell(10, 5);
    const auto err2 = state.recalculateErrors();
    QVERIFY(!err2.hasErrorsToggled);
    QCOMPARE(err2.changedCells.count(), static_cast<size_t>(1));
    QVERIFY(err2.changedCells.test(10));

    // 4. (0, 3) 제거 -> 0과 10의 충돌은 유지, 변경 셀은 3만
    state.setCell(3, 0);
    const auto err3 = state.recalculateErrors();
    QVERIFY(!err3.hasErrorsToggled);
    QCOMPARE(state.hasErrors(), true);
    QCOMPARE(err3.changedCells.count(), static_cast<size_t>(1));
    QVERIFY(err3.changedCells.test(3));
    QVERIFY(!state.isError(3));

    // 5. (1, 1) 제거 -> 모든 에러 해소, 변경 셀은 0과 10
    state.setCell(10, 0);
    const auto err4 = state.recalculateErrors();
    QVERIFY(err4.hasErrorsToggled);
    QCOMPARE(state.hasErrors(), false);
    QCOMPARE(state.isValidBoard(), true);
    QCOMPARE(err4.changedCells.count(), static_cast<size_t>(2));
    QVERIFY(err4.changedCells.test(0));
    QVERIFY(err4.changedCells.test(10));
}

void TestSudokuBoardState::testClearResetsAllState()
{
    SudokuBoardState state;
    state.setCell(0, 5);
    state.setCell(1, 5);
    state.recalculateErrors();
    QVERIFY(state.hasErrors());
    QVERIFY(state.isGiven(0));

    // 에러가 있던 보드 clear() -> wasErrors == true 반환 및 전체 초기화
    QCOMPARE(state.clear(), true);
    QCOMPARE(state.hasErrors(), false);
    QCOMPARE(state.isValidBoard(), true);

    for (int i{0}; i < 81; ++i) {
        QCOMPARE(state.value(i), 0);
        QCOMPARE(state.isError(i), false);
        QCOMPARE(state.isGiven(i), false);
        QCOMPARE(state.candidatesMask(i).count(), static_cast<size_t>(9));
    }

    // 이미 깨끗한 보드에서 clear() -> wasErrors == false 반환
    QCOMPARE(state.clear(), false);
}

void TestSudokuBoardState::testApplyBoardSnapshotAndSyncGiven()
{
    SudokuBoardState state;

    // 1. 비정상 크기 스냅샷 무시
    state.applyBoardSnapshot({}, true);
    QCOMPARE(state.value(0), 0);

    QVector<QVector<int>> badRowBoard(9, QVector<int>(9, 0));
    badRowBoard[0] = {5}; // 길이 != 9
    state.applyBoardSnapshot(badRowBoard, true);
    QCOMPARE(state.value(0), 0);

    // 2. updatePeerCandidates == false (비시각화 모드): 보드만 반영, 캐시/Given 미갱신
    QVector<QVector<int>> snap(9, QVector<int>(9, 0));
    snap[0][0] = 5;
    state.applyBoardSnapshot(snap, false);

    QCOMPARE(state.value(0), 5);
    QCOMPARE(state.isGiven(0), false);
    QVERIFY(state.candidatesMask(1).test(4)); // 캐시 갱신 생략됨

    // 일괄 동기화 후 캐시 및 Given 반영 검증
    state.recalculateAllCandidates();
    state.syncGivenCellsFromBoard();
    QVERIFY(!state.candidatesMask(1).test(4));
    QCOMPARE(state.isGiven(0), true);
    QCOMPARE(state.isGiven(1), false);

    // 3. updatePeerCandidates == true (시각화 모드): 변경 셀 주변 피어 캐시 즉시 증분 갱신
    snap[0][1] = 3;
    state.applyBoardSnapshot(snap, true);
    QCOMPARE(state.value(1), 3);
    QVERIFY(!state.candidatesMask(2).test(2)); // 같은 행 (0, 2)에서 숫자 3(비트 2) 제거
    QVERIFY(!state.candidatesMask(10).test(2)); // 같은 박스 (1, 1)에서 숫자 3 제거
}

QTEST_GUILESS_MAIN(TestSudokuBoardState)
#include "tst_sudoku_board_state.moc"