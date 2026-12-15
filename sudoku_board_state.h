#ifndef SUDOKU_BOARD_STATE_H
#define SUDOKU_BOARD_STATE_H

#include <QVector>
#include <array>
#include <bitset>

// 순수 스도쿠 보드 상태, 유효 후보 캐시, 에러/초기 숫자 마스크 등을 관리하는 값 객체
class SudokuBoardState
{
public:
    struct CellChangeResult {
        bool valueChanged{false};
        std::bitset<81> affectedPeers;
    };

    struct ErrorSyncResult {
        bool hasErrorsToggled{false};
        std::bitset<81> changedCells;
    };

    SudokuBoardState();

    // 상태 조회
    const QVector<QVector<int>>& board() const { return m_board; }
    int value(int cellIndex) const;
    bool isError(int cellIndex) const;
    bool hasErrors() const { return m_errorCells.any(); }
    bool isGiven(int cellIndex) const;
    const std::bitset<9>& candidatesMask(int cellIndex) const;
    bool isValidBoard() const;

    // 상태 변경
    CellChangeResult setCell(int cellIndex, int value);
    bool clear(); // 초기화 전 에러 보유 여부(wasErrors) 반환
    void applyBoardSnapshot(const QVector<QVector<int>>& newBoard, bool updatePeerCandidates);
    ErrorSyncResult recalculateErrors();
    void recalculateAllCandidates();
    void syncGivenCellsFromBoard();

private:
    QVector<QVector<int>> m_board;                      // 9x9, 0은 빈 칸
    std::bitset<81> m_errorCells;                       // 규칙 위반 셀 마스크
    std::bitset<81> m_isGiven;                          // 초기 문제(사용자/생성) 숫자 마스크
    std::array<std::bitset<9>, 81> m_candidateCache;    // 81개 셀 유효 후보 비트셋 캐시

    void updateCandidateCacheAt(int r, int c);                                              // 특정 셀의 후보 비트셋 캐시 갱신 헬퍼
    void updatePeerCandidatesAt(int r, int c, std::bitset<81>* updatedMask = nullptr);      // 특정 셀과 연관된 20여 개 셀 캐시 증분 갱신    
};

#endif // SUDOKU_BOARD_STATE_H