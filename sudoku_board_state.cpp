#include "sudoku_board_state.h"

#include "sudoku_solver.h"

#include <cstddef>
#include <vector>

SudokuBoardState::SudokuBoardState()
{
    m_board.resize(9);
    for (int i{0}; i < 9; ++i) {
        m_board[i].resize(9);
        m_board[i].fill(0);
    }

    recalculateAllCandidates();
}

int SudokuBoardState::value(int cellIndex) const
{
    if (cellIndex < 0 || cellIndex >= 81)
        return 0;
    return m_board[cellIndex / 9][cellIndex % 9];
}

bool SudokuBoardState::isError(int cellIndex) const
{
    if (cellIndex < 0 || cellIndex >= 81)
        return false;
    return m_errorCells.test(static_cast<size_t>(cellIndex));
}

bool SudokuBoardState::isGiven(int cellIndex) const
{
    if (cellIndex < 0 || cellIndex >= 81)
        return false;
    return m_isGiven.test(static_cast<size_t>(cellIndex));
}

const std::bitset<9>& SudokuBoardState::candidatesMask(int cellIndex) const
{
    static const std::bitset<9> emptyMask;
    if (cellIndex < 0 || cellIndex >= 81)
        return emptyMask;
    return m_candidateCache[static_cast<size_t>(cellIndex)];
}

bool SudokuBoardState::isValidBoard() const
{
    for (int r{0}; r < 9; ++r) {
        for (int c{0}; c < 9; ++c) {
            const int num{m_board[r][c]};
            if (num != 0 && !SudokuSolver::isValid(m_board, r, c, num, true)) {
                return false;
            }
        }
    }
    return true;
}

SudokuBoardState::CellChangeResult SudokuBoardState::setCell(int cellIndex, int value)
{
    CellChangeResult result;
    if (cellIndex < 0 || cellIndex >= 81 || value < 0 || value > 9)
        return result;

    const int r{cellIndex / 9};
    const int c{cellIndex % 9};
    if (m_board[r][c] == value)
        return result;

    m_board[r][c] = value;
    m_isGiven.set(static_cast<size_t>(cellIndex), value != 0);

    // 영향을 받는 자기 자신 + 피어 셀(최대 21개)을 비트셋 마스크로 추적하며 캐시 갱신
    updatePeerCandidatesAt(r, c, &result.affectedPeers);
    result.valueChanged = true;
    return result;
}

bool SudokuBoardState::clear()
{
    for (int i{0}; i < 9; ++i) {
        m_board[i].fill(0);
    }

    recalculateAllCandidates();

    const bool wasErrors{m_errorCells.any()};
    m_errorCells.reset();
    m_isGiven.reset();
    return wasErrors;
}

void SudokuBoardState::applyBoardSnapshot(const QVector<QVector<int>>& newBoard, bool updatePeerCandidates)
{
    if (newBoard.size() != 9)
        return;

    std::vector<int> changedIndices;
    for (int r{0}; r < 9; ++r) {
        if (newBoard[r].size() != 9 || m_board[r] == newBoard[r])
            continue;
        for (int c{0}; c < 9; ++c) {
            if (m_board[r][c] != newBoard[r][c]) {
                m_board[r][c] = newBoard[r][c];
                changedIndices.push_back(r * 9 + c);
            }
        }
    }

    // [캐시 갱신 설계 의도]
    // 1. 시각화 모드(updatePeerCandidates == true):
    // - 매 스텝마다 변경된 셀 주변 20여 개 셀의 후보 캐시를 증분 갱신하여 3x3 노트를 실시간 반영함.
    // 2. 비시각화 모드 (updatePeerCandidates == false):
    // 풀이 속도를 위해 중간 스텝의 캐시 계산을 의도적으로 생략하고, 완료 시 recalculateAllCandidate()로 일괄 동기화함.
    if (!changedIndices.empty() && updatePeerCandidates) {
        std::bitset<81> updatedMask;
        for (int idx : changedIndices) {
            updatePeerCandidatesAt(idx / 9, idx % 9, &updatedMask);
        }
    }
}

SudokuBoardState::ErrorSyncResult SudokuBoardState::recalculateErrors()
{
    ErrorSyncResult result;
    std::bitset<81> newErrors;

    for (int r{0}; r < 9; ++r) {
        for (int c{0}; c < 9; ++c) {
            const int num{m_board[r][c]};
            if (num != 0 && !SudokuSolver::isValid(m_board, r, c, num, true)) {
                newErrors.set(static_cast<size_t>(r * 9 + c));
            }
        }
    }

    if (m_errorCells != newErrors) {
        // XOR 연산 한 번으로 변경된 인덱스 비트 필드 획득 (힙 메모리 할당 0)
        result.changedCells = m_errorCells ^ newErrors;
        const bool wasErrors{m_errorCells.any()};
        m_errorCells = newErrors;
        result.hasErrorsToggled = (wasErrors != m_errorCells.any());
    }

    return result;
}

void SudokuBoardState::recalculateAllCandidates()
{
    for (int r{0}; r < 9; ++r) {
        for (int c{0}; c < 9; ++c) {
            updateCandidateCacheAt(r, c);
        }
    }
}

void SudokuBoardState::syncGivenCellsFromBoard()
{
    for (int r{0}; r < 9; ++r) {
        for (int c{0}; c < 9; ++c) {
            m_isGiven.set(static_cast<size_t>(r * 9 + c), m_board[r][c] != 0);
        }
    }
}

void SudokuBoardState::updateCandidateCacheAt(int r, int c)
{
    const size_t idx{static_cast<size_t>(r * 9 + c)};
    m_candidateCache[idx].reset();

    if (m_board[r][c] == 0) {
        for (int num{1}; num <= 9; ++num) {
            if (SudokuSolver::isValid(m_board, r, c, num)) {
                m_candidateCache[idx].set(num - 1); // 1~9 숫자를 0~8 비트에 저장
            }
        }
    }
}

void SudokuBoardState::updatePeerCandidatesAt(int r, int c, std::bitset<81>* updatedMask)
{
        int boxStartR{r - r % 3};
    int boxStartC{c - c % 3};

    // 외부에서 마스크가 주어지지 않은 경우 내부 로컬 마스크를 바인딩하여 중복 방문 차단
    std::bitset<81> localMask;
    std::bitset<81>& mask = updatedMask ? *updatedMask : localMask;

    // 이미 방문한 셀은 건너뛰고 최초 1회만 계산
    auto updateOnce = [this, &mask](int row, int col) {
        int idx{row * 9 + col};
        if (!mask.test(idx)) {
            mask.set(idx);
            updateCandidateCacheAt(row, col);
        }
    };

    // 1. 해당 셀 자체 캐시 갱신
    updateOnce(r, c);

    // 2. 동일 행 및 동일 열 캐시 갱신
    for (int i{0}; i < 9; ++i) {
        updateOnce(r, i);
        updateOnce(i, c);
    }

    // 3. 동일 3x3 박스 캐시 갱신
    for (int br{0}; br < 3; ++br) {
        for (int bc{0}; bc < 3; ++bc) {
            updateOnce(boxStartR + br, boxStartC + bc);
        }
    }
}