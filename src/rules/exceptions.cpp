#include "rules.hpp"
#include "utils.hpp"

#include <clang/AST/DeclCXX.h>
#include <clang/AST/ExprCXX.h>
#include <clang/AST/StmtCXX.h>

using namespace clang;
using namespace utils;

namespace
{
    bool isDerivedFrom(const CXXRecordDecl *derived, const CXXRecordDecl *base)
    {
        if (!derived || !base || !derived->hasDefinition() || !base->hasDefinition())
            return false;
        return derived->isDerivedFrom(base);
    }

    // V509: throw inside destructor or noexcept function
    void checkThrowInNoexcept(const CXXThrowExpr *throwExpr, const FunctionDecl *enclosingFn, ASTContext &ctx)
    {
        if (!enclosingFn)
            return;

        bool isDtor = isa<CXXDestructorDecl>(enclosingFn);
        bool isNoexcept = false;
        if (const auto *fpt = enclosingFn->getType()->getAs<FunctionProtoType>())
            isNoexcept = fpt->isNothrow();

        if (isDtor || isNoexcept)
        {
            std::string reason = isDtor ? "destructor" : "noexcept function";
            report(509, throwExpr->getThrowLoc(), throwExpr->getSourceRange(),
                   "'throw' inside a " + reason + " will call std::terminate", ctx);
        }
    }

    // V746: catch (MyException e) instead of catch (const MyException& e)
    void catchByValue(const CXXCatchStmt *catchStmt, ASTContext &ctx)
    {
        const VarDecl *var = catchStmt->getExceptionDecl();
        if (!var)
            return;

        QualType qt = var->getType();
        if (qt->isReferenceType() || qt->isPointerType())
            return;

        if (qt->isRecordType())
        {
            report(746, var->getLocation(), catchStmt->getSourceRange(),
                   "exception of type '" + qt.getAsString() + "' is caught by value; consider catching by const reference",
                   ctx);
        }
    }

    // V903 (custom): catch (...) {}
    void emptyCatchBlock(const CXXCatchStmt *catchStmt, ASTContext &ctx)
    {
        const auto *block = dyn_cast_or_null<CompoundStmt>(catchStmt->getHandlerBlock());
        if (!block || !block->body_empty())
            return;

        report(903, catchStmt->getCatchLoc(), SourceRange(catchStmt->getCatchLoc(), block->getRBracLoc()),
               "empty 'catch' block silently swallows the exception", ctx);
    }

    // V904 (custom): catch (Base&) before catch (Derived&)
    void unreachableCatchHandlers(const CXXTryStmt *tryStmt, ASTContext &ctx)
    {
        unsigned num = tryStmt->getNumHandlers();
        for (unsigned i = 0; i < num; ++i)
        {
            const CXXCatchStmt *earlier = tryStmt->getHandler(i);
            const VarDecl *earlierVar = earlier->getExceptionDecl();

            if (!earlierVar)
            {
                if (i + 1 < num)
                {
                    const CXXCatchStmt *next = tryStmt->getHandler(i + 1);
                    report(904, next->getCatchLoc(), next->getSourceRange(),
                           "catch handler is unreachable because 'catch (...)' appeared earlier", ctx);
                }
                break;
            }

            QualType earlierType = earlierVar->getType().getNonReferenceType().getUnqualifiedType();
            const CXXRecordDecl *earlierRec = earlierType->getAsCXXRecordDecl();
            if (!earlierRec)
                continue;

            for (unsigned j = i + 1; j < num; ++j)
            {
                const CXXCatchStmt *later = tryStmt->getHandler(j);
                const VarDecl *laterVar = later->getExceptionDecl();
                if (!laterVar)
                    continue;

                QualType laterType = laterVar->getType().getNonReferenceType().getUnqualifiedType();
                const CXXRecordDecl *laterRec = laterType->getAsCXXRecordDecl();
                if (!laterRec)
                    continue;

                if (earlierRec == laterRec || isDerivedFrom(laterRec, earlierRec))
                {
                    report(904, later->getCatchLoc(), later->getSourceRange(),
                           "catch handler for '" + laterType.getAsString() + "' is shadowed by earlier handler for '" +
                               earlierType.getAsString() + "'",
                           ctx);
                }
            }
        }
    }
}

namespace rules
{
    void onTry(const CXXTryStmt *stmt, ASTContext &ctx)
    {
        unreachableCatchHandlers(stmt, ctx);
    }

    void onCatch(const CXXCatchStmt *stmt, ASTContext &ctx)
    {
        catchByValue(stmt, ctx);
        emptyCatchBlock(stmt, ctx);
    }

    void onThrow(const CXXThrowExpr *expr, const FunctionDecl *enclosingFn, ASTContext &ctx)
    {
        checkThrowInNoexcept(expr, enclosingFn, ctx);
    }
}