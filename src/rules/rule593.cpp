#include "rules/rule593.hpp"
#include "diagnostics.hpp"

void rule593::check(clang::IfStmt *stmt, clang::ASTContext *context)
{
    if (!stmt || !context)
        return;

    const clang::Expr *cond = stmt->getCond();
    if (!cond)
        return;

    const clang::Expr *cleanCond = cond->IgnoreImpCasts();

    if (const auto *binOp = llvm::dyn_cast<clang::BinaryOperator>(cleanCond))
    {
        if (binOp->getOpcode() == clang::BO_Assign)
        {
            DiagnosticReporter::instance().report(
                593, binOp->getOperatorLoc(), binOp->getSourceRange(),
                "unparenthesized assignment in conditional expression (did you mean '=='?)",
                *context);
        }
    }
}