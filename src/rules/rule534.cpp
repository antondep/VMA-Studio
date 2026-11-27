#include "rules/rule534.hpp"
#include "diagnostics.hpp"

int rule534::getStepDirection(const clang::Expr *expr, const clang::VarDecl *&outVar)
{
    if (!expr)
        return 0;

    const clang::Expr *cleanExpr = expr->IgnoreParenImpCasts();

    if (const auto *unaryOp = llvm::dyn_cast<clang::UnaryOperator>(cleanExpr))
    {
        if (unaryOp->isIncrementDecrementOp())
        {
            if (const auto *declRef = llvm::dyn_cast<clang::DeclRefExpr>(
                    unaryOp->getSubExpr()->IgnoreParenImpCasts()))
            {
                outVar = llvm::dyn_cast<clang::VarDecl>(declRef->getDecl());
                if (outVar)
                {
                    return unaryOp->isIncrementOp() ? 1 : -1;
                }
            }
        }
    }

    if (const auto *binOp = llvm::dyn_cast<clang::BinaryOperator>(cleanExpr))
    {
        clang::BinaryOperatorKind op = binOp->getOpcode();
        if (op == clang::BO_AddAssign || op == clang::BO_SubAssign)
        {
            if (const auto *declRef = llvm::dyn_cast<clang::DeclRefExpr>(
                    binOp->getLHS()->IgnoreParenImpCasts()))
            {
                outVar = llvm::dyn_cast<clang::VarDecl>(declRef->getDecl());
                if (outVar)
                {
                    const auto *lit = llvm::dyn_cast<clang::IntegerLiteral>(
                        binOp->getRHS()->IgnoreParenImpCasts());
                    if (lit && lit->getValue().isStrictlyPositive())
                    {
                        return op == clang::BO_AddAssign ? 1 : -1;
                    }
                }
            }
        }
    }

    return 0;
}

int rule534::getCondDirection(const clang::Expr *expr, const clang::VarDecl *targetVar)
{
    if (!expr || !targetVar)
        return 0;

    const clang::Expr *cleanExpr = expr->IgnoreParenImpCasts();
    const auto *binOp = llvm::dyn_cast<clang::BinaryOperator>(cleanExpr);
    if (!binOp || !binOp->isRelationalOp())
        return 0;

    clang::BinaryOperatorKind op = binOp->getOpcode();
    const clang::Expr *lhs = binOp->getLHS()->IgnoreParenImpCasts();
    const clang::Expr *rhs = binOp->getRHS()->IgnoreParenImpCasts();

    if (const auto *lhsRef = llvm::dyn_cast<clang::DeclRefExpr>(lhs))
    {
        if (lhsRef->getDecl() == targetVar)
        {
            if (op == clang::BO_LT || op == clang::BO_LE)
                return 1;
            if (op == clang::BO_GT || op == clang::BO_GE)
                return -1;
        }
    }

    if (const auto *rhsRef = llvm::dyn_cast<clang::DeclRefExpr>(rhs))
    {
        if (rhsRef->getDecl() == targetVar)
        {
            if (op == clang::BO_GT || op == clang::BO_GE)
                return 1;
            if (op == clang::BO_LT || op == clang::BO_LE)
                return -1;
        }
    }

    return 0;
}

void rule534::check(clang::ForStmt *stmt, clang::ASTContext *context)
{
    if (!stmt || !context)
        return;

    const clang::VarDecl *stepVar = nullptr;
    int stepDir = getStepDirection(stmt->getInc(), stepVar);
    if (stepDir == 0 || !stepVar)
        return;

    int condDir = getCondDirection(stmt->getCond(), stepVar);
    if (condDir != 0 && stepDir != condDir)
    {
        clang::SourceRange range(stmt->getForLoc(), stmt->getRParenLoc());
        clang::SourceLocation caretLoc = stmt->getCond()->getExprLoc();
        std::string message = stepDir > 0
                                  ? "Loop counter '" + stepVar->getNameAsString() + "' increments while condition checks upper bound with '>' or '>='"
                                  : "Loop counter '" + stepVar->getNameAsString() + "' decrements while condition checks lower bound with '<' or '<='";

        DiagnosticReporter::instance().report(534, caretLoc, range, message, *context);
    }
}