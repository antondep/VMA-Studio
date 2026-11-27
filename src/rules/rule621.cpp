#include "rules/rule621.hpp"
#include "diagnostics.hpp"

bool rule621::isZeroLiteral(const clang::Expr *expr)
{
    if (!expr)
        return false;
    const clang::Expr *cleanExpr = expr->IgnoreParenImpCasts();
    if (const auto *lit = llvm::dyn_cast<clang::IntegerLiteral>(cleanExpr))
    {
        return lit->getValue() == 0;
    }
    return false;
}

bool rule621::isUnsignedVar(const clang::Expr *expr)
{
    if (!expr)
        return false;
    const clang::Expr *cleanExpr = expr->IgnoreParenImpCasts();
    if (const auto *declRef = llvm::dyn_cast<clang::DeclRefExpr>(cleanExpr))
    {
        if (const auto *var = llvm::dyn_cast<clang::VarDecl>(declRef->getDecl()))
        {
            return var->getType()->isUnsignedIntegerType();
        }
    }
    return false;
}

void rule621::check(clang::ForStmt *stmt, clang::ASTContext *context)
{
    if (!stmt || !context)
        return;

    const clang::Expr *cond = stmt->getCond();
    if (!cond)
        return;

    const auto *binOp = llvm::dyn_cast<clang::BinaryOperator>(cond->IgnoreParenImpCasts());
    if (!binOp)
        return;

    clang::BinaryOperatorKind op = binOp->getOpcode();
    const clang::Expr *lhs = binOp->getLHS();
    const clang::Expr *rhs = binOp->getRHS();

    bool suspicious = false;
    std::string message;

    if (isUnsignedVar(lhs) && isZeroLiteral(rhs))
    {
        if (op == clang::BO_GE)
        {
            suspicious = true;
            message = "Unsigned variable is always >= 0, causing an infinite loop";
        }
        else if (op == clang::BO_LT)
        {
            suspicious = true;
            message = "Unsigned variable is never < 0, loop body is unreachable";
        }
    }
    else if (isZeroLiteral(lhs) && isUnsignedVar(rhs))
    {
        if (op == clang::BO_LE)
        {
            suspicious = true;
            message = "Unsigned variable is always >= 0, causing an infinite loop";
        }
        else if (op == clang::BO_GT)
        {
            suspicious = true;
            message = "Unsigned variable is never < 0, loop body is unreachable";
        }
    }

    if (suspicious)
    {
        clang::SourceRange range(stmt->getForLoc(), stmt->getRParenLoc());
        clang::SourceLocation caretLoc = binOp->getOperatorLoc();
        DiagnosticReporter::instance().report(621, caretLoc, range, message, *context);
    }
}