#include "rules.hpp"
#include "utils.hpp"

#include <clang/AST/ExprCXX.h>

using namespace clang;
using namespace utils;

namespace
{
    SourceRange header(const ForStmt *stmt)
    {
        return SourceRange(stmt->getForLoc(), stmt->getRParenLoc());
    }

    const BinaryOperator *comparison(const Expr *cond)
    {
        const auto *bin = dyn_cast_or_null<BinaryOperator>(cond ? cond->IgnoreParenImpCasts() : nullptr);
        return bin && bin->isComparisonOp() ? bin : nullptr;
    }

    int step(const Expr *inc, const VarDecl *&var)
    {
        var = nullptr;
        if (!inc)
            return 0;
        inc = inc->IgnoreParenImpCasts();

        if (const auto *u = dyn_cast<UnaryOperator>(inc); u && u->isIncrementDecrementOp())
        {
            var = asVar(u->getSubExpr());
            return var ? (u->isIncrementOp() ? 1 : -1) : 0;
        }
        if (const auto *b = dyn_cast<BinaryOperator>(inc); b && b->isAssignmentOp())
        {
            var = asVar(b->getLHS());
            auto amount = intValue(b->getRHS());
            if (var && amount && amount->isStrictlyPositive())
            {
                if (b->getOpcode() == BO_AddAssign)
                    return 1;
                if (b->getOpcode() == BO_SubAssign)
                    return -1;
            }
            return 0;
        }
        return 0;
    }

    // V533: for (i = 0; i < 10; ++j)
    void wrongVariableIncremented(const ForStmt *stmt, ASTContext &ctx)
    {
        const BinaryOperator *cmp = comparison(stmt->getCond());
        const VarDecl *incVar = nullptr;
        step(stmt->getInc(), incVar);
        if (!cmp || !incVar)
            return;

        const VarDecl *lhs = asVar(cmp->getLHS());
        const VarDecl *rhs = asVar(cmp->getRHS());
        if ((!lhs && !rhs) || lhs == incVar || rhs == incVar)
            return;

        const VarDecl *condVar = lhs ? lhs : rhs;
        report(533, stmt->getInc()->getExprLoc(), header(stmt),
               "loop condition checks '" + condVar->getNameAsString() + "' while increment modifies '" +
                   incVar->getNameAsString() + "'",
               ctx);
    }

    // V534: for (i = 0; i > 10; ++i)
    void wrongDirection(const ForStmt *stmt, ASTContext &ctx)
    {
        const VarDecl *var = nullptr;
        int stepDir = step(stmt->getInc(), var);
        const BinaryOperator *cmp = comparison(stmt->getCond());
        if (!stepDir || !cmp || !cmp->isRelationalOp())
            return;

        bool less = cmp->getOpcode() == BO_LT || cmp->getOpcode() == BO_LE;
        int condDir = 0;
        if (asVar(cmp->getLHS()) == var)
            condDir = less ? 1 : -1;
        else if (asVar(cmp->getRHS()) == var)
            condDir = less ? -1 : 1;

        if (condDir && condDir != stepDir)
            report(534, cmp->getExprLoc(), header(stmt),
                   "loop counter '" + var->getNameAsString() + "' " +
                       (stepDir > 0 ? "increments" : "decrements") +
                       " but the condition expects it to " + (stepDir > 0 ? "decrease" : "increase"),
                   ctx);
    }

    // V621: for (unsigned i = 10; i >= 0; --i)
    void unsignedComparedWithZero(const Expr *cond, SourceRange range, ASTContext &ctx)
    {
        const BinaryOperator *cmp = comparison(cond);
        if (!cmp)
            return;
        auto isUnsigned = [](const Expr *e)
        {
            const VarDecl *v = asVar(e);
            return v && v->getType()->isUnsignedIntegerType();
        };

        BinaryOperatorKind op = cmp->getOpcode();
        bool alwaysTrue = (isUnsigned(cmp->getLHS()) && isZero(cmp->getRHS()) && op == BO_GE) ||
                          (isZero(cmp->getLHS()) && isUnsigned(cmp->getRHS()) && op == BO_LE);
        bool alwaysFalse = (isUnsigned(cmp->getLHS()) && isZero(cmp->getRHS()) && op == BO_LT) ||
                           (isZero(cmp->getLHS()) && isUnsigned(cmp->getRHS()) && op == BO_GT);

        if (alwaysTrue)
            report(621, cmp->getOperatorLoc(), range,
                   "unsigned variable is always >= 0, causing an infinite loop", ctx);
        else if (alwaysFalse)
            report(621, cmp->getOperatorLoc(), range,
                   "unsigned variable is never < 0, loop body is unreachable", ctx);
    }

    const VarDecl *initialValue(const Stmt *init, llvm::APSInt &value)
    {
        const VarDecl *var = nullptr;
        const Expr *valueExpr = nullptr;

        if (const auto *decl = dyn_cast_or_null<DeclStmt>(init); decl && decl->isSingleDecl())
        {
            var = dyn_cast<VarDecl>(decl->getSingleDecl());
            valueExpr = var ? var->getInit() : nullptr;
        }
        else if (const auto *assign = dyn_cast_or_null<BinaryOperator>(init);
                 assign && assign->getOpcode() == BO_Assign)
        {
            var = asVar(assign->getLHS());
            valueExpr = assign->getRHS();
        }

        auto v = intValue(valueExpr);
        if (!var || !v)
            return nullptr;
        value = *v;
        return var;
    }

    // V654: for (int i = 10; i < 5; ++i)
    void falseOnFirstIteration(const ForStmt *stmt, ASTContext &ctx)
    {
        llvm::APSInt start;
        const VarDecl *var = initialValue(stmt->getInit(), start);
        const BinaryOperator *cmp = comparison(stmt->getCond());
        if (!var || !cmp)
            return;

        BinaryOperatorKind op = cmp->getOpcode();
        std::optional<llvm::APSInt> bound;
        if (asVar(cmp->getLHS()) == var)
            bound = intValue(cmp->getRHS());
        else if (asVar(cmp->getRHS()) == var)
        {
            bound = intValue(cmp->getLHS());
            op = BinaryOperator::reverseComparisonOp(op);
        }
        if (!bound)
            return;

        int c = llvm::APSInt::compareValues(start, *bound);
        bool holds = (op == BO_LT && c < 0) || (op == BO_LE && c <= 0) || (op == BO_GT && c > 0) ||
                     (op == BO_GE && c >= 0) || (op == BO_EQ && c == 0) || (op == BO_NE && c != 0);
        if (!holds)
            report(654, cmp->getExprLoc(), header(stmt),
                   "loop condition is always false on the first iteration", ctx);
    }
}

namespace
{
    bool hasContinue(const Stmt *s)
    {
        if (!s || isa<ForStmt, WhileStmt, DoStmt, CXXForRangeStmt, LambdaExpr>(s))
            return false;
        if (isa<ContinueStmt>(s))
            return true;
        for (const Stmt *child : s->children())
            if (hasContinue(child))
                return true;
        return false;
    }

    // V612: while (x) { ...; break; }  -- the loop body runs at most once
    void exitsOnFirstIteration(const Stmt *body, ASTContext &ctx)
    {
        const auto *block = dyn_cast_or_null<CompoundStmt>(body);
        if (!block || block->body_empty())
            return;
        const Stmt *last = block->body_back();
        if (!isa<BreakStmt, ReturnStmt>(last) || hasContinue(block))
            return;
        report(612, last->getBeginLoc(), last->getSourceRange(),
               std::string("unconditional '") + (isa<BreakStmt>(last) ? "break" : "return") +
                   "' at the end of the loop body: the loop runs at most once",
               ctx);
    }
}

namespace rules
{
    void onFor(const ForStmt *stmt, ASTContext &ctx)
    {
        wrongVariableIncremented(stmt, ctx);
        wrongDirection(stmt, ctx);
        unsignedComparedWithZero(stmt->getCond(), header(stmt), ctx);
        falseOnFirstIteration(stmt, ctx);
        assignmentInCondition(stmt->getCond(), ctx);
        oddSemicolon(stmt->getBody(), stmt->getForLoc(), "for", false, ctx);
        exitsOnFirstIteration(stmt->getBody(), ctx);
    }

    void onWhile(const WhileStmt *stmt, ASTContext &ctx)
    {
        SourceRange range(stmt->getWhileLoc(), stmt->getRParenLoc());
        unsignedComparedWithZero(stmt->getCond(), range, ctx);
        assignmentInCondition(stmt->getCond(), ctx);
        oddSemicolon(stmt->getBody(), stmt->getWhileLoc(), "while", false, ctx);
        exitsOnFirstIteration(stmt->getBody(), ctx);
    }
}