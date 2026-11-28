#include <clang/ASTMatchers/ASTMatchFinder.h>
#include "clang/ASTMatchers/ASTMatchers.h"

#include "../../include/utils.hpp"

using namespace clang::ast_matchers;

StatementMatcher matcher514 = binaryOperator(
    hasOperatorName("/"),
    hasLHS(sizeOfExpr(has(ignoringParens(declRefExpr().bind("el1"))))),
    hasRHS(sizeOfExpr(has(ignoringParens(arraySubscriptExpr(has(ignoringImpCasts(declRefExpr().bind("el2"))))))))
);

clang::LangOptions lo;

class MyPrinter: public MatchFinder::MatchCallback {
public:
    virtual void run(const MatchFinder::MatchResult& result) {
        const clang::DeclRefExpr *OP1 = result.Nodes.getNodeAs<clang::DeclRefExpr>("el1");
        const clang::DeclRefExpr *OP2 = result.Nodes.getNodeAs<clang::DeclRefExpr>("el2");

        if (areSameExpr(result.Context, OP1, OP2)) {
            llvm::outs << "rule 514 found\n";
        }
    }
};
