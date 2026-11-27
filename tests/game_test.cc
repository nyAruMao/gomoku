#include "game.hpp"

#include <gtest/gtest.h>

#include <array>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct GameSnapshot {
    std::array<int, board_size * board_size> stones{};
    GameState state;
    std::optional<bool> winner;
    bool side_to_move;
    std::array<double, 2> scores;

    bool operator==(const GameSnapshot &) const = default;
};

GameSnapshot snapshot(const Game &game) {
    GameSnapshot result{{}, game.state(), game.winner(), game.side_to_move(),
                        {game.eval(false), game.eval(true)}};
    for (int y = 0; y < board_size; ++y) {
        for (int x = 0; x < board_size; ++x) {
            result.stones[y * board_size + x] = game.board().at(x, y);
        }
    }
    return result;
}

Move move_at(int x, int y, bool side) {
    return {static_cast<u8>(x), static_cast<u8>(y), side};
}

TEST(GameTest, StartsEmptyWithBlackToMove) {
    Game game;
    const auto initial = snapshot(game);
    EXPECT_EQ(initial.state, GameState::PLAYING);
    EXPECT_FALSE(initial.winner.has_value());
    EXPECT_FALSE(initial.side_to_move);
    EXPECT_EQ(initial.stones, (std::array<int, board_size * board_size>{}));
    EXPECT_EQ(initial.scores, (std::array<double, 2>{}));
    EXPECT_EQ(game.recall_move(), ret::Failed);
    EXPECT_EQ(snapshot(game), initial);
}

TEST(GameTest, RejectsOutOfBoundsMovesAndWrongTurnsWithoutChangingState) {
    Game game;
    const auto initial = snapshot(game);
    for (const Move move : {Move{board_size, 0, false}, Move{0, board_size, false},
                            Move{255, 255, false}, Move{0, 0, true}}) {
        EXPECT_EQ(game.make_move(move), ret::Failed);
        EXPECT_EQ(snapshot(game), initial);
    }
    ASSERT_EQ(game.make_move({0, 0, false}), ret::Okay);
    const auto after_black = snapshot(game);
    EXPECT_EQ(game.make_move({1, 0, false}), ret::Failed);
    EXPECT_EQ(snapshot(game), after_black);
    EXPECT_TRUE(game.side_to_move());
}

TEST(GameTest, CannotReplaceEitherPlayersStone) {
    Game game;
    ASSERT_EQ(game.make_move({0, 0, false}), ret::Okay);
    ASSERT_EQ(game.make_move({1, 0, true}), ret::Okay);
    const auto played = snapshot(game);

    EXPECT_EQ(game.make_move({0, 0, false}), ret::Failed);
    EXPECT_EQ(game.make_move({1, 0, false}), ret::Failed);
    EXPECT_EQ(snapshot(game), played);
    EXPECT_EQ(game.board().at(0, 0), 1);
    EXPECT_EQ(game.board().at(1, 0), 2);

    ASSERT_EQ(game.make_move({2, 0, false}), ret::Okay);
    EXPECT_EQ(game.board().at(1, 0), 2);
    ASSERT_EQ(game.recall_move(), ret::Okay);
    EXPECT_EQ(snapshot(game), played);
    ASSERT_EQ(game.recall_move(), ret::Okay);
    EXPECT_EQ(game.board().at(0, 0), 1);
    EXPECT_TRUE(game.board().is_empty(1, 0));
    EXPECT_TRUE(game.side_to_move());
}

TEST(BoardTest, RecallCannotRemoveTheOtherSidesStone) {
    Board board;
    board.make_move({0, 0, false});
    board.make_move({1, 0, true});

    EXPECT_EQ(board.recall_move({1, 0, false}), ret::Failed);
    EXPECT_EQ(board.recall_move({0, 0, true}), ret::Failed);
    EXPECT_EQ(board.at(0, 0), 1);
    EXPECT_EQ(board.at(1, 0), 2);
}

TEST(GameTest, EitherSideCanWinInAllFourDirections) {
    struct Line { int x, y, dx, dy; };
    constexpr Line lines[] = {{5, 5, 1, 0}, {5, 5, 0, 1}, {5, 5, 1, 1},
                              {5, 9, 1, -1}, {0, 4, 1, -1}};
    for (const auto &[x, y, dx, dy] : lines) {
        for (const bool side : {false, true}) {
            SCOPED_TRACE(::testing::Message() << x << ',' << y << ' ' << dx << ',' << dy << " side=" << side);
            Game game;
            for (int i = 0; i < 5; ++i) {
                if (side) {
                    ASSERT_EQ(game.make_move(move_at(i * 2, 14, false)), ret::Okay);
                }
                ASSERT_EQ(game.make_move(move_at(x + i * dx, y + i * dy, side)), ret::Okay);
                if (i < 4) {
                    EXPECT_EQ(game.state(), GameState::PLAYING);
                    EXPECT_FALSE(game.winner().has_value());
                    if (!side) {
                        ASSERT_EQ(game.make_move(move_at(i * 2, 14, true)), ret::Okay);
                    }
                }
            }
            EXPECT_EQ(game.state(), GameState::FINISHED);
            EXPECT_EQ(game.winner(), std::optional<bool>(side));

            const auto won = snapshot(game);
            EXPECT_EQ(game.make_move({14, 13, !side}), ret::Failed);
            EXPECT_EQ(snapshot(game), won);

            ASSERT_EQ(game.recall_move(), ret::Okay);
            EXPECT_EQ(game.state(), GameState::PLAYING);
            EXPECT_FALSE(game.winner().has_value());
            EXPECT_EQ(game.side_to_move(), side);
            EXPECT_TRUE(game.board().is_empty(x + 4 * dx, y + 4 * dy));
            EXPECT_EQ(game.make_move(move_at(x + 4 * dx, y + 4 * dy, side)), ret::Okay);
            EXPECT_EQ(snapshot(game), won);
        }
    }
}

TEST(GameTest, JoiningTwoRunsIntoSixWins) {
    Game game;
    constexpr int black_columns[] = {2, 3, 5, 6, 7};
    for (int i = 0; i < 5; ++i) {
        ASSERT_EQ(game.make_move(move_at(black_columns[i], 7, false)), ret::Okay);
        ASSERT_EQ(game.make_move(move_at(i * 2, 14, true)), ret::Okay);
    }

    ASSERT_EQ(game.state(), GameState::PLAYING);
    ASSERT_EQ(game.make_move({4, 7, false}), ret::Okay);
    EXPECT_EQ(game.state(), GameState::FINISHED);
    EXPECT_EQ(game.winner(), std::optional<bool>(false));
}

TEST(GameTest, FillingTheBoardWithoutFiveEndsInADraw) {
    std::array<std::vector<Move>, 2> moves;
    for (int y = 0; y < board_size; ++y) {
        for (int x = 0; x < board_size; ++x) {
            const bool side = (x + 2 * y) % 4 >= 2;
            moves[side].push_back(move_at(x, y, side));
        }
    }

    Game game;
    constexpr int move_count = board_size * board_size;
    for (int i = 0; i < move_count; ++i) {
        ASSERT_EQ(game.state(), GameState::PLAYING);
        ASSERT_EQ(game.make_move(moves[i % 2][i / 2]), ret::Okay);
    }
    EXPECT_EQ(game.state(), GameState::FINISHED);
    EXPECT_FALSE(game.winner().has_value());

    ASSERT_EQ(game.recall_move(), ret::Okay);
    EXPECT_EQ(game.state(), GameState::PLAYING);
    const auto last = moves[0].back();
    EXPECT_TRUE(game.board().is_empty(last.x, last.y));
    ASSERT_EQ(game.make_move(last), ret::Okay);
    EXPECT_EQ(game.state(), GameState::FINISHED);
    EXPECT_FALSE(game.winner().has_value());
}

TEST(TerminalTest, RepromptsForBadInputAndOccupiedSquares) {
    Game game;
    std::istringstream input("bad\n-1 0\n256 0\n0 0\n0 0\n1 0\nq\n");
    std::ostringstream output;
    game.start(input, output);

    EXPECT_EQ(game.board().at(0, 0), 1);
    EXPECT_EQ(game.board().at(1, 0), 2);
    EXPECT_FALSE(game.side_to_move());
    EXPECT_EQ(game.state(), GameState::PLAYING);
    EXPECT_NE(output.str().find("Enter two coordinates from 0 to 14."), std::string::npos);
    EXPECT_NE(output.str().find("That square is occupied."), std::string::npos);
    EXPECT_NE(output.str().find("X  O"), std::string::npos);
}

TEST(TerminalTest, AnnouncesTheWinnerAndStopsReadingMoves) {
    Game game;
    std::istringstream input("0 0\n0 1\n1 0\n1 1\n2 0\n2 1\n3 0\n3 1\n4 0\n5 5\n");
    std::ostringstream output;
    game.start(input, output);

    EXPECT_NE(output.str().find("Black wins."), std::string::npos);
    EXPECT_EQ(game.winner(), std::optional<bool>(false));
    std::string remaining;
    EXPECT_TRUE(static_cast<bool>(std::getline(input, remaining)));
    EXPECT_EQ(remaining, "5 5");
}

TEST(TerminalTest, BotGamePlaysToCompletionWithNoInput) {
    Game game(GameMode::BVB, {}, {});
    std::istringstream input;
    std::ostringstream output;
    game.start(input, output);

    EXPECT_EQ(game.state(), GameState::FINISHED);
    EXPECT_NE(output.str().find("wins."), std::string::npos);
}

} // namespace
