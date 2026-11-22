#include "rules/rule560.hpp"
#include "diagnostics.hpp"
#include <clang/AST/ExprCXX.h>

const clang::Expr *rule560::findBoolLiteral(const clang::Expr *expr)
{
    if (!expr)
        return nullptr;

    const clang::Expr *cleanExpr = expr->IgnoreParenImpCasts();

    if (llvm::isa<clang::CXXBoolLiteralExpr>(cleanExpr))
        return cleanExpr;

    if (const auto *binOp = llvm::dyn_cast<clang::BinaryOperator>(cleanExpr))
    {
        if (binOp->isLogicalOp())
        {
            if (const clang::Expr *lit = findBoolLiteral(binOp->getLHS()))
                return lit;
            return findBoolLiteral(binOp->getRHS());
        }
    }

    return nullptr;
}

void rule560::check(clang::IfStmt *stmt, clang::ASTContext *context)
{
    if (!stmt || !context)
        return;

    const clang::Expr *cond = stmt->getCond();
    if (!cond)
        return;

    const auto *binOp = llvm::dyn_cast<clang::BinaryOperator>(cond->IgnoreParenImpCasts());
    if (!binOp || !binOp->isLogicalOp())
        return;

    if (const clang::Expr *lit = findBoolLiteral(binOp))
    {
        DiagnosticReporter::instance().report(
            560, lit->getBeginLoc(), binOp->getSourceRange(),
            "a part of conditional expression is always true/false",
            *context);
    }
}