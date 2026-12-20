#include "rules.hpp"
#include "utils.hpp"

#include <clang/AST/DeclCXX.h>
#include <clang/AST/ExprCXX.h>
#include <clang/AST/StmtCXX.h>

#include <set>
#include <string>

using namespace clang;
using namespace utils;

namespace
{
    bool isStdContainerType(QualType qt)
    {
        qt = qt.getNonReferenceType().getUnqualifiedType();
        const auto *rec = qt->getAsCXXRecordDecl();
        if (!rec)
            return false;
        std::string name = rec->getQualifiedNameAsString();
        static const std::set<std::string> kContainers = {
            "std::vector", "std::list", "std::forward_list", "std::deque",
            "std::set", "std::multiset", "std::unordered_set", "std::unordered_multiset",
            "std::map", "std::multimap", "std::unordered_map", "std::unordered_multimap",
            "std::string", "std::basic_string", "std::array"};
        return kContainers.count(name) > 0;
    }

    bool isAssociativeContainerType(QualType qt)
    {
        qt = qt.getNonReferenceType().getUnqualifiedType();
        const auto *rec = qt->getAsCXXRecordDecl();
        if (!rec)
            return false;
        std::string name = rec->getQualifiedNameAsString();
        static const std::set<std::string> kAssoc = {
            "std::set", "std::multiset", "std::unordered_set", "std::unordered_multiset",
            "std::map", "std::multimap", "std::unordered_map", "std::unordered_multimap"};
        return kAssoc.count(name) > 0;
    }

    bool isSizeCall(const Expr *e, const CXXMemberCallExpr *&callOut)
    {
        e = e ? e->IgnoreParenImpCasts() : nullptr;
        const auto *call = dyn_cast_or_null<CXXMemberCallExpr>(e);
        if (!call)
            return false;
        const CXXMethodDecl *method = call->getMethodDecl();
        if (!method || method->getNameAsString() != "size" || call->getNumArgs() != 0)
            return false;
        const Expr *obj = call->getImplicitObjectArgument();
        if (!obj || !isStdContainerType(obj->getType()))
            return false;
        callOut = call;
        return true;
    }

    // V815: c.size() == 0, c.size() != 0, c.size() > 0, 0 == c.size(), etc.
    void sizeComparedWithZero(const BinaryOperator *op, ASTContext &ctx)
    {
        if (!op->isComparisonOp())
            return;

        const CXXMemberCallExpr *call = nullptr;
        bool leftSize = isSizeCall(op->getLHS(), call) && isZero(op->getRHS());
        bool rightSize = !leftSize && isSizeCall(op->getRHS(), call) && isZero(op->getLHS());
        if (!leftSize && !rightSize)
            return;

        BinaryOperatorKind kind = op->getOpcode();
        bool matches =
            (leftSize && (kind == BO_EQ || kind == BO_NE || kind == BO_GT || kind == BO_LE)) ||
            (rightSize && (kind == BO_EQ || kind == BO_NE || kind == BO_LT || kind == BO_GE));

        if (matches)
        {
            report(815, op->getOperatorLoc(), op->getSourceRange(),
                   "use 'empty()' instead of comparing 'size()' with 0", ctx);
        }
    }

    // V783: modifying a container while iterating over it in a range-based for loop
    bool isMutatingMethod(const std::string &name)
    {
        static const std::set<std::string> kMutating = {
            "push_back", "emplace_back", "pop_back",
            "push_front", "emplace_front", "pop_front",
            "insert", "emplace", "erase", "clear", "resize", "assign"};
        return kMutating.count(name) > 0;
    }

    void checkMutatedInRangeFor(const Stmt *s, const VarDecl *containerVar, ASTContext &ctx)
    {
        if (!s)
            return;
        if (const auto *call = dyn_cast<CXXMemberCallExpr>(s))
        {
            const CXXMethodDecl *method = call->getMethodDecl();
            const Expr *obj = call->getImplicitObjectArgument();
            if (method && obj && asVar(obj) == containerVar && isMutatingMethod(method->getNameAsString()))
            {
                report(783, call->getExprLoc(), call->getSourceRange(),
                       "container '" + containerVar->getNameAsString() + "' is modified via '" +
                           method->getNameAsString() + "' inside a range-based 'for' loop",
                       ctx);
            }
        }
        for (const Stmt *child : s->children())
            checkMutatedInRangeFor(child, containerVar, ctx);
    }

    // V905 (custom): std::endl inside a loop body
    void checkEndlInLoop(const Stmt *s, ASTContext &ctx)
    {
        if (!s || isa<LambdaExpr>(s))
            return;

        if (const auto *dre = dyn_cast<DeclRefExpr>(s))
        {
            if (const auto *fd = dyn_cast<FunctionDecl>(dre->getDecl()))
            {
                if (fd->getQualifiedNameAsString() == "std::endl")
                {
                    report(905, dre->getBeginLoc(), dre->getSourceRange(),
                           "use '\\n' instead of 'std::endl' inside a loop to avoid flushing on every iteration",
                           ctx);
                }
            }
        }
        for (const Stmt *child : s->children())
            checkEndlInLoop(child, ctx);
    }

    // V906 (custom): std::find(m.begin(), m.end(), key) on associative container
    void stdFindOnAssociative(const CallExpr *call, ASTContext &ctx)
    {
        const FunctionDecl *callee = call->getDirectCallee();
        if (!callee || callee->getQualifiedNameAsString() != "std::find" || call->getNumArgs() < 3)
            return;

        const auto *beginCall = dyn_cast<CXXMemberCallExpr>(call->getArg(0)->IgnoreParenImpCasts());
        if (!beginCall)
            return;
        const Expr *obj = beginCall->getImplicitObjectArgument();
        if (!obj || !isAssociativeContainerType(obj->getType()))
            return;

        report(906, call->getBeginLoc(), call->getSourceRange(),
               "use member '.find()' instead of 'std::find()' on associative container", ctx);
    }
}

namespace rules
{
    void onContainerBinaryOp(const BinaryOperator *op, ASTContext &ctx)
    {
        sizeComparedWithZero(op, ctx);
    }

    void onContainerCall(const CallExpr *call, ASTContext &ctx)
    {
        stdFindOnAssociative(call, ctx);
    }

    void onRangeFor(const CXXForRangeStmt *stmt, ASTContext &ctx)
    {
        const Expr *rangeInit = stmt->getRangeInit();
        const VarDecl *containerVar = asVar(rangeInit);
        if (containerVar && isStdContainerType(containerVar->getType()))
            checkMutatedInRangeFor(stmt->getBody(), containerVar, ctx);

        checkEndlInLoop(stmt->getBody(), ctx);
    }

    void onLoopEndl(const Stmt *body, ASTContext &ctx)
    {
        checkEndlInLoop(body, ctx);
    }
}