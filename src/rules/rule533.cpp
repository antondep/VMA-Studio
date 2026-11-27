#include "rules/rule533.hpp"
#include "diagnostics.hpp"

const clang::VarDecl *rule533::extractModifiedVar(const clang::Expr *expr)
{
    if (!expr)
        return nullptr;

    const clang::Expr *cleanExpr = expr->IgnoreParenImpCasts();

    if (const auto *unaryOp = llvm::dyn_cast<clang::UnaryOperator>(cleanExpr))
    {
        if (unaryOp->isIncrementDecrementOp())
        {
            if (const auto *declRef = llvm::dyn_cast<clang::DeclRefExpr>(
                    unaryOp->getSubExpr()->IgnoreParenImpCasts()))
            {
                return llvm::dyn_cast<clang::VarDecl>(declRef->getDecl());
            }
        }
    }

    if (const auto *binOp = llvm::dyn_cast<clang::BinaryOperator>(cleanExpr))
    {
        if (binOp->isAssignmentOp())
        {
            if (const auto *declRef = llvm::dyn_cast<clang::DeclRefExpr>(
                    binOp->getLHS()->IgnoreParenImpCasts()))
            {
                return llvm::dyn_cast<clang::VarDecl>(declRef->getDecl());
            }
        }
    }

    return nullptr;
}

const clang::VarDecl *rule533::extractComparedVar(const clang::Expr *expr)
{
    if (!expr)
        return nullptr;

    const clang::Expr *cleanExpr = expr->IgnoreParenImpCasts();

    if (const auto *binOp = llvm::dyn_cast<clang::BinaryOperator>(cleanExpr))
    {
        if (binOp->isComparisonOp())
        {
            if (const auto *lhsRef = llvm::dyn_cast<clang::DeclRefExpr>(
                    binOp->getLHS()->IgnoreParenImpCasts()))
            {
                if (const auto *var = llvm::dyn_cast<clang::VarDecl>(lhsRef->getDecl()))
                {
                    return var;
                }
            }
            if (const auto *rhsRef = llvm::dyn_cast<clang::DeclRefExpr>(
                    binOp->getRHS()->IgnoreParenImpCasts()))
            {
                if (const auto *var = llvm::dyn_cast<clang::VarDecl>(rhsRef->getDecl()))
                {
                    return var;
                }
            }
        }
    }

    return nullptr;
}

void rule533::check(clang::ForStmt *stmt, clang::ASTContext *context)
{
    if (!stmt || !context)
        return;

    const clang::VarDecl *condVar = extractComparedVar(stmt->getCond());
    const clang::VarDecl *incVar = extractModifiedVar(stmt->getInc());

    if (condVar && incVar && condVar != incVar)
    {
        clang::SourceRange range(stmt->getForLoc(), stmt->getRParenLoc());
        clang::SourceLocation caretLoc = stmt->getInc()->getExprLoc();
        std::string message = "Loop condition checks '" + condVar->getNameAsString() +
                              "' while increment modifies '" + incVar->getNameAsString() + "'";

        DiagnosticReporter::instance().report(533, caretLoc, range, message, *context);
    }
}