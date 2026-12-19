#include "rules.hpp"
#include "utils.hpp"

#include <clang/AST/ExprCXX.h>
#include <clang/Basic/SourceManager.h>
#include <clang/Lex/Lexer.h>

using namespace clang;
using namespace utils;

namespace
{
    // V517: if (x == 1) ... else if (x == 2) ... else if (x == 1)
    void repeatedElseIf(const IfStmt *stmt, ASTContext &ctx)
    {
        const Expr *first = stmt->getCond();
        for (const auto *next = dyn_cast_or_null<IfStmt>(stmt->getElse()); next;
             next = dyn_cast_or_null<IfStmt>(next->getElse()))
        {
            if (sameExpr(first, next->getCond(), ctx))
                report(517, next->getCond()->getBeginLoc(), next->getCond()->getSourceRange(),
                       "identical condition in 'if' and 'else if' (first used at line " +
                           std::to_string(lineOf(first->getBeginLoc(), ctx)) + ")",
                       ctx);
        }
    }

    // V523: if (c) { x = 42; } else { x = 42; }
    void sameBranches(const IfStmt *stmt, ASTContext &ctx)
    {
        const Stmt *elseBranch = stmt->getElse();
        if (!elseBranch || isa<IfStmt>(elseBranch))
            return;
        if (sameStmt(stmt->getThen(), elseBranch, ctx))
            report(523, stmt->getIfLoc(), SourceRange(stmt->getIfLoc(), stmt->getRParenLoc()),
                   "the 'then' statement is equivalent to the 'else' statement (else at line " +
                       std::to_string(lineOf(stmt->getElseLoc(), ctx)) + ")",
                   ctx);
    }

    const Expr *findBoolLiteral(const Expr *e)
    {
        e = e->IgnoreParenImpCasts();
        if (isa<CXXBoolLiteralExpr>(e))
            return e;
        if (const auto *bin = dyn_cast<BinaryOperator>(e); bin && bin->isLogicalOp())
        {
            if (const Expr *lit = findBoolLiteral(bin->getLHS()))
                return lit;
            return findBoolLiteral(bin->getRHS());
        }
        return nullptr;
    }

    // V560: if (a && true)
    void constantInCondition(const IfStmt *stmt, ASTContext &ctx)
    {
        const auto *bin = dyn_cast_or_null<BinaryOperator>(
            stmt->getCond() ? stmt->getCond()->IgnoreParenImpCasts() : nullptr);
        if (!bin || !bin->isLogicalOp())
            return;
        if (const Expr *lit = findBoolLiteral(bin))
            report(560, lit->getBeginLoc(), bin->getSourceRange(),
                   "a part of conditional expression is always true/false", ctx);
    }
}

namespace rules
{
    // V593: if (a = 3), while (x = next())  --  written with extra parentheses
    void assignmentInCondition(const Expr *cond, ASTContext &ctx)
    {
        if (!cond)
            return;
        const auto *bin = dyn_cast<BinaryOperator>(cond->IgnoreImpCasts());
        if (bin && bin->getOpcode() == BO_Assign)
            report(593, bin->getOperatorLoc(), bin->getSourceRange(),
                   "unparenthesized assignment in conditional expression (did you mean '=='?)", ctx);
    }

    // V529: if (x);   for (...); { ... }
    void oddSemicolon(const Stmt *body, SourceLocation keyword, const char *keywordName,
                      bool hasElse, ASTContext &ctx)
    {
        const auto *empty = dyn_cast_or_null<NullStmt>(body);
        if (!empty || empty->hasLeadingEmptyMacro() || hasElse)
            return;

        bool isIf = std::string(keywordName) == "if";
        if (!isIf)
        {
            auto next = Lexer::findNextToken(empty->getSemiLoc(), ctx.getSourceManager(), ctx.getLangOpts());
            if (!next || !next->is(tok::l_brace))
                return;
        }
        report(529, empty->getSemiLoc(), SourceRange(keyword, empty->getSemiLoc()),
               std::string("odd semicolon after '") + keywordName +
                   "': the following code is not part of it",
               ctx);
    }

    void onIf(const IfStmt *stmt, ASTContext &ctx)
    {
        repeatedElseIf(stmt, ctx);
        sameBranches(stmt, ctx);
        constantInCondition(stmt, ctx);
        assignmentInCondition(stmt->getCond(), ctx);
        oddSemicolon(stmt->getThen(), stmt->getIfLoc(), "if", stmt->getElse() != nullptr, ctx);
    }
}