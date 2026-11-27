#include "rules/rule654.hpp"
#include "diagnostics.hpp"

bool rule654::extractInitValue(const clang::Stmt *initStmt,
                               const clang::VarDecl *&outVar,
                               llvm::APSInt &outVal)
{
    if (!initStmt)
        return false;

    if (const auto *declStmt = llvm::dyn_cast<clang::DeclStmt>(initStmt))
    {
        if (!declStmt->isSingleDecl())
            return false;
        if (const auto *varDecl = llvm::dyn_cast<clang::VarDecl>(declStmt->getSingleDecl()))
        {
            const clang::Expr *initExpr = varDecl->getInit();
            if (!initExpr)
                return false;
            const clang::Expr *cleanInit = initExpr->IgnoreParenImpCasts();
            if (const auto *lit = llvm::dyn_cast<clang::IntegerLiteral>(cleanInit))
            {
                outVar = varDecl;
                outVal = llvm::APSInt(lit->getValue(), lit->getType()->isUnsignedIntegerType());
                return true;
            }
            if (const auto *unary = llvm::dyn_cast<clang::UnaryOperator>(cleanInit))
            {
                if (unary->getOpcode() == clang::UO_Minus)
                {
                    if (const auto *lit = llvm::dyn_cast<clang::IntegerLiteral>(
                            unary->getSubExpr()->IgnoreParenImpCasts()))
                    {
                        llvm::APSInt val(lit->getValue(), false);
                        outVar = varDecl;
                        outVal = -val;
                        return true;
                    }
                }
            }
        }
    }

    if (const auto *binOp = llvm::dyn_cast<clang::BinaryOperator>(initStmt))
    {
        if (binOp->getOpcode() == clang::BO_Assign)
        {
            const auto *declRef = llvm::dyn_cast<clang::DeclRefExpr>(
                binOp->getLHS()->IgnoreParenImpCasts());
            if (!declRef)
                return false;
            const auto *varDecl = llvm::dyn_cast<clang::VarDecl>(declRef->getDecl());
            if (!varDecl)
                return false;

            const clang::Expr *cleanRHS = binOp->getRHS()->IgnoreParenImpCasts();
            if (const auto *lit = llvm::dyn_cast<clang::IntegerLiteral>(cleanRHS))
            {
                outVar = varDecl;
                outVal = llvm::APSInt(lit->getValue(), lit->getType()->isUnsignedIntegerType());
                return true;
            }
            if (const auto *unary = llvm::dyn_cast<clang::UnaryOperator>(cleanRHS))
            {
                if (unary->getOpcode() == clang::UO_Minus)
                {
                    if (const auto *lit = llvm::dyn_cast<clang::IntegerLiteral>(
                            unary->getSubExpr()->IgnoreParenImpCasts()))
                    {
                        llvm::APSInt val(lit->getValue(), false);
                        outVar = varDecl;
                        outVal = -val;
                        return true;
                    }
                }
            }
        }
    }

    return false;
}

bool rule654::evaluateCondition(const clang::Expr *condExpr,
                                const clang::VarDecl *targetVar,
                                const llvm::APSInt &initVal,
                                bool &outResult)
{
    if (!condExpr || !targetVar)
        return false;

    const auto *binOp = llvm::dyn_cast<clang::BinaryOperator>(condExpr->IgnoreParenImpCasts());
    if (!binOp || !binOp->isComparisonOp())
        return false;

    clang::BinaryOperatorKind op = binOp->getOpcode();
    const clang::Expr *lhs = binOp->getLHS()->IgnoreParenImpCasts();
    const clang::Expr *rhs = binOp->getRHS()->IgnoreParenImpCasts();

    llvm::APSInt boundVal;
    bool varOnLeft = false;

    if (const auto *lhsRef = llvm::dyn_cast<clang::DeclRefExpr>(lhs))
    {
        if (lhsRef->getDecl() != targetVar)
            return false;
        if (const auto *lit = llvm::dyn_cast<clang::IntegerLiteral>(rhs))
        {
            boundVal = llvm::APSInt(lit->getValue(), lit->getType()->isUnsignedIntegerType());
            varOnLeft = true;
        }
        else
        {
            return false;
        }
    }
    else if (const auto *rhsRef = llvm::dyn_cast<clang::DeclRefExpr>(rhs))
    {
        if (rhsRef->getDecl() != targetVar)
            return false;
        if (const auto *lit = llvm::dyn_cast<clang::IntegerLiteral>(lhs))
        {
            boundVal = llvm::APSInt(lit->getValue(), lit->getType()->isUnsignedIntegerType());
            varOnLeft = false;
        }
        else
        {
            return false;
        }
    }
    else
    {
        return false;
    }

    int cmp = varOnLeft
                  ? llvm::APSInt::compareValues(initVal, boundVal)
                  : llvm::APSInt::compareValues(boundVal, initVal);

    switch (op)
    {
    case clang::BO_LT:
        outResult = (cmp < 0);
        return true;
    case clang::BO_LE:
        outResult = (cmp <= 0);
        return true;
    case clang::BO_GT:
        outResult = (cmp > 0);
        return true;
    case clang::BO_GE:
        outResult = (cmp >= 0);
        return true;
    case clang::BO_EQ:
        outResult = (cmp == 0);
        return true;
    case clang::BO_NE:
        outResult = (cmp != 0);
        return true;
    default:
        return false;
    }
}

void rule654::check(clang::ForStmt *stmt, clang::ASTContext *context)
{
    if (!stmt || !context)
        return;

    const clang::VarDecl *initVar = nullptr;
    llvm::APSInt initVal;
    if (!extractInitValue(stmt->getInit(), initVar, initVal))
        return;

    bool firstIterCond = true;
    if (evaluateCondition(stmt->getCond(), initVar, initVal, firstIterCond) && !firstIterCond)
    {
        clang::SourceRange range(stmt->getForLoc(), stmt->getRParenLoc());
        clang::SourceLocation caretLoc = stmt->getCond()->getExprLoc();
        std::string message = "Loop condition is always false on the first iteration";

        DiagnosticReporter::instance().report(654, caretLoc, range, message, *context);
    }
}