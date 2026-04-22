#include "Evalvisitor.h"
#include "Python3Lexer.h"
#include "Python3Parser.h"
#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>
#include <limits>

using namespace antlr4;

// ==================== BigInt Implementation ====================

BigInt::BigInt(int64_t n) {
    if (n == 0) {
        digits = {0};
        negative = false;
        return;
    }
    negative = n < 0;
    uint64_t un = negative ? -n : n;
    while (un > 0) {
        digits.push_back(un % 10);
        un /= 10;
    }
}

BigInt::BigInt(const std::string &s) {
    if (s.empty()) {
        digits = {0};
        return;
    }
    size_t start = 0;
    if (s[0] == '-') {
        negative = true;
        start = 1;
    } else if (s[0] == '+') {
        start = 1;
    }
    // Parse digits
    for (int i = s.size() - 1; i >= (int)start; i--) {
        if (std::isdigit(s[i])) {
            digits.push_back(s[i] - '0');
        } else {
            throw std::runtime_error("Invalid digit in BigInt string");
        }
    }
    // Remove leading zeros
    while (digits.size() > 1 && digits.back() == 0) {
        digits.pop_back();
    }
    if (digits.size() == 1 && digits[0] == 0) {
        negative = false;
    }
}

std::string BigInt::toString() const {
    if (isZero()) return "0";
    std::string s;
    if (negative) s += '-';
    for (int i = digits.size() - 1; i >= 0; i--) {
        s += char('0' + digits[i]);
    }
    return s;
}

BigInt BigInt::abs(const BigInt &a) {
    BigInt result = a;
    result.negative = false;
    return result;
}

BigInt BigInt::operator-() const {
    BigInt result = *this;
    if (!isZero()) {
        result.negative = !negative;
    }
    return result;
}

bool operator==(const BigInt &a, const BigInt &b) {
    if (a.negative != b.negative) return false;
    if (a.digits.size() != b.digits.size()) return false;
    for (size_t i = 0; i < a.digits.size(); i++) {
        if (a.digits[i] != b.digits[i]) return false;
    }
    return true;
}

bool operator<(const BigInt &a, const BigInt &b) {
    if (a.negative != b.negative) return a.negative;
    if (a.digits.size() != b.digits.size()) {
        return a.negative ? a.digits.size() > b.digits.size() : a.digits.size() < b.digits.size();
    }
    for (int i = a.digits.size() - 1; i >= 0; i--) {
        if (a.digits[i] != b.digits[i]) {
            return a.negative ? a.digits[i] > b.digits[i] : a.digits[i] < b.digits[i];
        }
    }
    return false; // equal
}

bool operator>(const BigInt &a, const BigInt &b) { return b < a; }
bool operator<=(const BigInt &a, const BigInt &b) { return !(a > b); }
bool operator>=(const BigInt &a, const BigInt &b) { return !(a < b); }
bool operator!=(const BigInt &a, const BigInt &b) { return !(a == b); }

BigInt operator+(const BigInt &a, const BigInt &b) {
    if (a.negative == b.negative) {
        BigInt result;
        result.negative = a.negative;
        size_t maxLen = std::max(a.digits.size(), b.digits.size());
        int carry = 0;
        for (size_t i = 0; i < maxLen || carry; i++) {
            int sum = carry;
            if (i < a.digits.size()) sum += a.digits[i];
            if (i < b.digits.size()) sum += b.digits[i];
            result.digits.push_back(sum % 10);
            carry = sum / 10;
        }
        return result;
    } else {
        // a + b = a - (-b)
        if (a.negative) return b - (-a);
        else return a - (-b);
    }
}

BigInt operator-(const BigInt &a, const BigInt &b) {
    if (a.negative != b.negative) {
        // a - b = a + (-b)
        return a + (-b);
    }
    if (a.negative) {
        // (-a) - (-b) = b - a
        return (-b) - (-a);
    }
    // Both positive, a >= b
    if (a < b) {
        return -(b - a);
    }
    BigInt result;
    int borrow = 0;
    for (size_t i = 0; i < a.digits.size(); i++) {
        int diff = a.digits[i] - borrow;
        if (i < b.digits.size()) diff -= b.digits[i];
        if (diff < 0) {
            diff += 10;
            borrow = 1;
        } else {
            borrow = 0;
        }
        result.digits.push_back(diff);
    }
    // Remove leading zeros
    while (result.digits.size() > 1 && result.digits.back() == 0) {
        result.digits.pop_back();
    }
    return result;
}

BigInt operator*(const BigInt &a, const BigInt &b) {
    if (a.isZero() || b.isZero()) return BigInt(0);
    BigInt result;
    result.negative = a.negative != b.negative;
    result.digits.resize(a.digits.size() + b.digits.size(), 0);
    for (size_t i = 0; i < a.digits.size(); i++) {
        int carry = 0;
        for (size_t j = 0; j < b.digits.size() || carry; j++) {
            long long cur = result.digits[i + j] + carry;
            if (j < b.digits.size()) cur += a.digits[i] * b.digits[j];
            result.digits[i + j] = cur % 10;
            carry = cur / 10;
        }
    }
    while (result.digits.size() > 1 && result.digits.back() == 0) {
        result.digits.pop_back();
    }
    return result;
}

BigInt BigInt::divmod(const BigInt &a, const BigInt &b, BigInt &remainder) {
    if (b.isZero()) throw std::runtime_error("Division by zero");
    if (a.isZero()) {
        remainder = BigInt(0);
        return BigInt(0);
    }
    BigInt absA = abs(a);
    BigInt absB = abs(b);
    if (absA < absB) {
        remainder = a;
        return BigInt(0);
    }
    // Long division
    BigInt quotient;
    quotient.digits.clear();
    BigInt current;
    for (int i = absA.digits.size() - 1; i >= 0; i--) {
        current.digits.insert(current.digits.begin(), absA.digits[i]);
        // Remove leading zeros
        while (current.digits.size() > 1 && current.digits.back() == 0) {
            current.digits.pop_back();
        }
        int digit = 0;
        while (current >= absB) {
            current = current - absB;
            digit++;
        }
        quotient.digits.insert(quotient.digits.begin(), digit);
    }
    // Remove leading zeros
    while (quotient.digits.size() > 1 && quotient.digits.back() == 0) {
        quotient.digits.pop_back();
    }
    quotient.negative = a.negative != b.negative;
    remainder = current;
    remainder.negative = a.negative;
    if (remainder.isZero()) remainder.negative = false;
    return quotient;
}

BigInt operator/(const BigInt &a, const BigInt &b) {
    BigInt remainder;
    return BigInt::divmod(a, b, remainder);
}

BigInt operator%(const BigInt &a, const BigInt &b) {
    BigInt remainder;
    BigInt::divmod(a, b, remainder);
    return remainder;
}

// ==================== Value Implementation ====================

std::string Value::toString() const {
    switch (type) {
        case ValueType::NONE: return "None";
        case ValueType::BOOL: return boolVal ? "True" : "False";
        case ValueType::INT: return intVal.toString();
        case ValueType::FLOAT: {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(6) << floatVal;
            std::string s = oss.str();
            // Remove trailing zeros after decimal point
            size_t dot = s.find('.');
            if (dot != std::string::npos) {
                while (s.back() == '0') s.pop_back();
                if (s.back() == '.') s.pop_back();
            }
            return s;
        }
        case ValueType::STRING: return strVal;
        case ValueType::TUPLE: {
            std::string s = "(";
            for (size_t i = 0; i < tupleVal.size(); i++) {
                if (i > 0) s += ", ";
                s += tupleVal[i].toString();
            }
            if (tupleVal.size() == 1) s += ",";
            s += ")";
            return s;
        }
    }
    return "";
}

bool Value::toBool() const {
    switch (type) {
        case ValueType::NONE: return false;
        case ValueType::BOOL: return boolVal;
        case ValueType::INT: return !intVal.isZero();
        case ValueType::FLOAT: return floatVal != 0.0;
        case ValueType::STRING: return !strVal.empty();
        case ValueType::TUPLE: return !tupleVal.empty();
    }
    return false;
}

double Value::toFloat() const {
    switch (type) {
        case ValueType::NONE: return 0.0;
        case ValueType::BOOL: return boolVal ? 1.0 : 0.0;
        case ValueType::INT: {
            // Convert BigInt to double (approximate)
            std::string s = intVal.toString();
            try {
                return std::stod(s);
            } catch (...) {
                return intVal.negative ? -std::numeric_limits<double>::infinity()
                                       : std::numeric_limits<double>::infinity();
            }
        }
        case ValueType::FLOAT: return floatVal;
        case ValueType::STRING: {
            try {
                return std::stod(strVal);
            } catch (...) {
                throw std::runtime_error("invalid literal for float(): " + strVal);
            }
        }
        case ValueType::TUPLE: throw std::runtime_error("cannot convert tuple to float");
    }
    return 0.0;
}

BigInt Value::toInt() const {
    switch (type) {
        case ValueType::NONE: return BigInt(0);
        case ValueType::BOOL: return BigInt(boolVal ? 1 : 0);
        case ValueType::INT: return intVal;
        case ValueType::FLOAT: {
            // Truncate toward zero
            double f = floatVal;
            if (f >= 0) f = std::floor(f);
            else f = std::ceil(f);
            return BigInt(static_cast<int64_t>(f));
        }
        case ValueType::STRING: {
            try {
                return BigInt(strVal);
            } catch (...) {
                throw std::runtime_error("invalid literal for int(): " + strVal);
            }
        }
        case ValueType::TUPLE: throw std::runtime_error("cannot convert tuple to int");
    }
    return BigInt(0);
}

// ==================== EvalVisitor Implementation ====================

EvalVisitor::EvalVisitor() {
    // Initialize built-in functions
    // They will be handled specially in atom_expr
}

EvalVisitor::Scope &EvalVisitor::currentScope() {
    if (localScopeStack.empty()) return globalScope;
    return localScopeStack.back();
}

const EvalVisitor::Scope &EvalVisitor::currentScope() const {
    if (localScopeStack.empty()) return globalScope;
    return localScopeStack.back();
}

Value EvalVisitor::getVariable(const std::string &name) const {
    // Check local scopes from innermost to outermost
    for (auto it = localScopeStack.rbegin(); it != localScopeStack.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) return found->second;
    }
    // Check global scope
    auto found = globalScope.find(name);
    if (found != globalScope.end()) return found->second;
    throw std::runtime_error("name '" + name + "' is not defined");
}

void EvalVisitor::setVariable(const std::string &name, const Value &val) {
    // If variable exists in any local scope, update it
    for (auto it = localScopeStack.rbegin(); it != localScopeStack.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) {
            found->second = val;
            return;
        }
    }
    // Otherwise set in current scope
    currentScope()[name] = val;
}

void EvalVisitor::pushScope() {
    localScopeStack.emplace_back();
}

void EvalVisitor::popScope() {
    if (!localScopeStack.empty()) {
        localScopeStack.pop_back();
    }
}

Value EvalVisitor::implicitConvert(const Value &a, const Value &b) {
    // If types are same, no conversion needed
    if (a.type == b.type) return a;

    // Convert to common type: int -> float -> string (for some operations)
    // For arithmetic: int + float -> float
    if ((a.type == ValueType::INT && b.type == ValueType::FLOAT) ||
        (a.type == ValueType::FLOAT && b.type == ValueType::INT)) {
        // Promote to float
        return Value(ValueType::FLOAT);
    }
    // For comparison with None, bool, etc.
    return a; // Default: no conversion
}

Value EvalVisitor::promoteToFloat(const Value &v) {
    if (v.type == ValueType::INT) {
        return Value(v.toFloat());
    }
    return v;
}

// ==================== Visitor Methods ====================

std::any EvalVisitor::visitFile_input(Python3Parser::File_inputContext *ctx) {
    for (auto stmt : ctx->stmt()) {
        visit(stmt);
    }
    return nullptr;
}

std::any EvalVisitor::visitFuncdef(Python3Parser::FuncdefContext *ctx) {
    std::string funcName = ctx->NAME()->getText();
    FuncDef funcDef;

    // Get parameters
    auto paramsCtx = ctx->parameters();
    if (paramsCtx->typedargslist()) {
        auto typedargs = paramsCtx->typedargslist();
        auto tfpdefs = typedargs->tfpdef();
        auto tests = typedargs->test();
        size_t paramCount = tfpdefs.size();
        size_t defaultCount = tests.size();

        for (size_t i = 0; i < paramCount; i++) {
            std::string paramName = tfpdefs[i]->NAME()->getText();
            funcDef.paramNames.push_back(paramName);
            if (i >= paramCount - defaultCount) {
                // Has default value
                Value defaultValue = eval(tests[i - (paramCount - defaultCount)]);
                funcDef.defaultValues.push_back(defaultValue);
            }
        }
    }

    funcDef.body = ctx->suite();
    functions[funcName] = funcDef;
    return nullptr;
}

std::any EvalVisitor::visitParameters(Python3Parser::ParametersContext *ctx) {
    return visitChildren(ctx);
}

std::any EvalVisitor::visitTypedargslist(Python3Parser::TypedargslistContext *ctx) {
    return visitChildren(ctx);
}

std::any EvalVisitor::visitTfpdef(Python3Parser::TfpdefContext *ctx) {
    return visitChildren(ctx);
}

std::any EvalVisitor::visitStmt(Python3Parser::StmtContext *ctx) {
    if (ctx->simple_stmt()) return visit(ctx->simple_stmt());
    if (ctx->compound_stmt()) return visit(ctx->compound_stmt());
    return nullptr;
}

std::any EvalVisitor::visitSimple_stmt(Python3Parser::Simple_stmtContext *ctx) {
    return visit(ctx->small_stmt());
}

std::any EvalVisitor::visitSmall_stmt(Python3Parser::Small_stmtContext *ctx) {
    if (ctx->expr_stmt()) return visit(ctx->expr_stmt());
    if (ctx->flow_stmt()) return visit(ctx->flow_stmt());
    return nullptr;
}

std::any EvalVisitor::visitExpr_stmt(Python3Parser::Expr_stmtContext *ctx) {
    auto testlists = ctx->testlist();
    if (ctx->augassign()) {
        // Augmented assignment: x += y
        Value left = eval(testlists[0]);
        Value right = eval(testlists[1]);
        std::string op = ctx->augassign()->getText();

        // Apply operation
        Value result;
        if (op == "+=") {
            result = left.type == ValueType::STRING ?
                Value(left.strVal + right.toString()) :
                Value(left.toFloat() + right.toFloat());
        } else if (op == "-=") {
            result = Value(left.toFloat() - right.toFloat());
        } else if (op == "*=") {
            if (left.type == ValueType::STRING && right.type == ValueType::INT) {
                std::string repeated;
                for (BigInt i = 0; i < right.toInt(); i = i + BigInt(1)) {
                    repeated += left.strVal;
                }
                result = Value(repeated);
            } else {
                result = Value(left.toFloat() * right.toFloat());
            }
        } else if (op == "/=") {
            result = Value(left.toFloat() / right.toFloat());
        } else if (op == "//=") {
            result = Value(left.toInt() / right.toInt());
        } else if (op == "%=") {
            result = Value(left.toInt() % right.toInt());
        }

        // Store result back to variable
        // For now, assume single variable on left
        auto atomCtx = dynamic_cast<Python3Parser::AtomContext*>(testlists[0]->test(0)->or_test()->and_test(0)->not_test(0)->comparison()->arith_expr(0)->term(0)->factor(0)->atom_expr()->atom());
        if (atomCtx && atomCtx->NAME()) {
            std::string varName = atomCtx->NAME()->getText();
            setVariable(varName, result);
        }
    } else {
        // Normal assignment: x = y = z
        Value rightmost = eval(testlists.back());
        for (size_t i = 0; i < testlists.size() - 1; i++) {
            // For now, simple variable assignment
            auto testlist = testlists[i];
            if (testlist->test().size() == 1) {
                auto atomCtx = dynamic_cast<Python3Parser::AtomContext*>(testlist->test(0)->or_test()->and_test(0)->not_test(0)->comparison()->arith_expr(0)->term(0)->factor(0)->atom_expr()->atom());
                if (atomCtx && atomCtx->NAME()) {
                    std::string varName = atomCtx->NAME()->getText();
                    setVariable(varName, rightmost);
                }
            }
        }
    }
    return nullptr;
}

std::any EvalVisitor::visitAugassign(Python3Parser::AugassignContext *ctx) {
    return visitChildren(ctx);
}

std::any EvalVisitor::visitFlow_stmt(Python3Parser::Flow_stmtContext *ctx) {
    if (ctx->break_stmt()) return visit(ctx->break_stmt());
    if (ctx->continue_stmt()) return visit(ctx->continue_stmt());
    if (ctx->return_stmt()) return visit(ctx->return_stmt());
    return nullptr;
}

std::any EvalVisitor::visitBreak_stmt(Python3Parser::Break_stmtContext *ctx) {
    throw BreakException();
}

std::any EvalVisitor::visitContinue_stmt(Python3Parser::Continue_stmtContext *ctx) {
    throw ContinueException();
}

std::any EvalVisitor::visitReturn_stmt(Python3Parser::Return_stmtContext *ctx) {
    if (ctx->testlist()) {
        Value retVal = eval(ctx->testlist());
        throw ReturnException(retVal);
    } else {
        throw ReturnException(Value(ValueType::NONE));
    }
}

std::any EvalVisitor::visitCompound_stmt(Python3Parser::Compound_stmtContext *ctx) {
    if (ctx->if_stmt()) return visit(ctx->if_stmt());
    if (ctx->while_stmt()) return visit(ctx->while_stmt());
    if (ctx->funcdef()) return visit(ctx->funcdef());
    return nullptr;
}

std::any EvalVisitor::visitIf_stmt(Python3Parser::If_stmtContext *ctx) {
    auto tests = ctx->test();
    auto suites = ctx->suite();

    // Check if condition
    Value cond = eval(tests[0]);
    if (cond.toBool()) {
        return visit(suites[0]);
    }

    // Check elifs
    for (size_t i = 1; i < tests.size(); i++) {
        cond = eval(tests[i]);
        if (cond.toBool()) {
            return visit(suites[i]);
        }
    }

    // Else
    if (ctx->ELSE()) {
        return visit(suites.back());
    }

    return nullptr;
}

std::any EvalVisitor::visitWhile_stmt(Python3Parser::While_stmtContext *ctx) {
    while (true) {
        try {
            Value cond = eval(ctx->test());
            if (!cond.toBool()) break;
            visit(ctx->suite());
        } catch (const BreakException &) {
            break;
        } catch (const ContinueException &) {
            continue;
        }
    }
    return nullptr;
}

std::any EvalVisitor::visitSuite(Python3Parser::SuiteContext *ctx) {
    if (ctx->simple_stmt()) {
        return visit(ctx->simple_stmt());
    } else {
        for (auto stmt : ctx->stmt()) {
            visit(stmt);
        }
    }
    return nullptr;
}

std::any EvalVisitor::visitTest(Python3Parser::TestContext *ctx) {
    return std::any(eval(ctx));
}

Value EvalVisitor::eval(Python3Parser::TestContext *ctx) {
    return eval(ctx->or_test());
}

std::any EvalVisitor::visitOr_test(Python3Parser::Or_testContext *ctx) {
    return std::any(eval(ctx));
}

Value EvalVisitor::eval(Python3Parser::Or_testContext *ctx) {
    auto and_tests = ctx->and_test();
    Value result = eval(and_tests[0]);
    for (size_t i = 1; i < and_tests.size(); i++) {
        if (result.toBool()) return result; // short-circuit
        result = eval(and_tests[i]);
    }
    return result;
}

std::any EvalVisitor::visitAnd_test(Python3Parser::And_testContext *ctx) {
    return std::any(eval(ctx));
}

Value EvalVisitor::eval(Python3Parser::And_testContext *ctx) {
    auto not_tests = ctx->not_test();
    Value result = eval(not_tests[0]);
    for (size_t i = 1; i < not_tests.size(); i++) {
        if (!result.toBool()) return result; // short-circuit
        result = eval(not_tests[i]);
    }
    return result;
}

std::any EvalVisitor::visitNot_test(Python3Parser::Not_testContext *ctx) {
    return std::any(eval(ctx));
}

Value EvalVisitor::eval(Python3Parser::Not_testContext *ctx) {
    if (ctx->NOT()) {
        Value val = eval(ctx->not_test());
        return Value(!val.toBool());
    } else {
        return eval(ctx->comparison());
    }
}

std::any EvalVisitor::visitComparison(Python3Parser::ComparisonContext *ctx) {
    return std::any(eval(ctx));
}

Value EvalVisitor::eval(Python3Parser::ComparisonContext *ctx) {
    auto arith_exprs = ctx->arith_expr();
    auto comp_ops = ctx->comp_op();

    // If no comparison operators, just return the arithmetic expression
    if (comp_ops.empty()) {
        return eval(arith_exprs[0]);
    }

    Value left = eval(arith_exprs[0]);
    for (size_t i = 0; i < comp_ops.size(); i++) {
        Value right = eval(arith_exprs[i + 1]);
        std::string op = comp_ops[i]->getText();

        bool result = false;
        if (op == "<") result = left.toFloat() < right.toFloat();
        else if (op == ">") result = left.toFloat() > right.toFloat();
        else if (op == "<=") result = left.toFloat() <= right.toFloat();
        else if (op == ">=") result = left.toFloat() >= right.toFloat();
        else if (op == "==") result = left.toString() == right.toString();
        else if (op == "!=") result = left.toString() != right.toString();

        if (!result) return Value(false);
        left = right; // For chained comparisons
    }
    return Value(true);
}

std::any EvalVisitor::visitComp_op(Python3Parser::Comp_opContext *ctx) {
    return visitChildren(ctx);
}

std::any EvalVisitor::visitArith_expr(Python3Parser::Arith_exprContext *ctx) {
    return std::any(eval(ctx));
}

Value EvalVisitor::eval(Python3Parser::Arith_exprContext *ctx) {
    auto terms = ctx->term();
    auto ops = ctx->addorsub_op();

    Value result = eval(terms[0]);
    for (size_t i = 0; i < ops.size(); i++) {
        Value right = eval(terms[i + 1]);
        std::string op = ops[i]->getText();

        if (op == "+") {
            if (result.type == ValueType::STRING || right.type == ValueType::STRING) {
                result = Value(result.toString() + right.toString());
            } else {
                result = Value(result.toFloat() + right.toFloat());
            }
        } else if (op == "-") {
            result = Value(result.toFloat() - right.toFloat());
        }
    }
    return result;
}

std::any EvalVisitor::visitAddorsub_op(Python3Parser::Addorsub_opContext *ctx) {
    return visitChildren(ctx);
}

std::any EvalVisitor::visitTerm(Python3Parser::TermContext *ctx) {
    return std::any(eval(ctx));
}

Value EvalVisitor::eval(Python3Parser::TermContext *ctx) {
    auto factors = ctx->factor();
    auto ops = ctx->muldivmod_op();

    Value result = eval(factors[0]);
    for (size_t i = 0; i < ops.size(); i++) {
        Value right = eval(factors[i + 1]);
        std::string op = ops[i]->getText();

        if (op == "*") {
            if (result.type == ValueType::STRING && right.type == ValueType::INT) {
                std::string repeated;
                for (BigInt i = 0; i < right.toInt(); i = i + BigInt(1)) {
                    repeated += result.strVal;
                }
                result = Value(repeated);
            } else {
                result = Value(result.toFloat() * right.toFloat());
            }
        } else if (op == "/") {
            result = Value(result.toFloat() / right.toFloat());
        } else if (op == "//") {
            result = Value(result.toInt() / right.toInt());
        } else if (op == "%") {
            result = Value(result.toInt() % right.toInt());
        }
    }
    return result;
}

std::any EvalVisitor::visitMuldivmod_op(Python3Parser::Muldivmod_opContext *ctx) {
    return visitChildren(ctx);
}

std::any EvalVisitor::visitFactor(Python3Parser::FactorContext *ctx) {
    return std::any(eval(ctx));
}

Value EvalVisitor::eval(Python3Parser::FactorContext *ctx) {
    if (ctx->atom_expr()) {
        return eval(ctx->atom_expr());
    } else {
        // Unary + or -
        Value val = eval(ctx->factor());
        std::string op = ctx->getStart()->getText();
        if (op == "+") return val;
        else if (op == "-") {
            if (val.type == ValueType::INT) return Value(-val.intVal);
            else if (val.type == ValueType::FLOAT) return Value(-val.floatVal);
            else throw std::runtime_error("bad operand type for unary -");
        }
    }
    return Value();
}

std::any EvalVisitor::visitAtom_expr(Python3Parser::Atom_exprContext *ctx) {
    return std::any(eval(ctx));
}

Value EvalVisitor::eval(Python3Parser::Atom_exprContext *ctx) {
    Value atomVal = eval(ctx->atom());

    if (ctx->trailer()) {
        // Function call
        auto trailer = ctx->trailer();
        auto arglist = trailer->arglist();

        std::vector<Value> args;
        if (arglist) {
            auto arguments = arglist->argument();
            for (auto arg : arguments) {
                auto tests = arg->test();
                if (tests.size() == 1) {
                    // Positional argument
                    args.push_back(eval(tests[0]));
                } else if (tests.size() == 2) {
                    // Keyword argument (name=value)
                    // For now, treat as positional
                    args.push_back(eval(tests[1]));
                }
            }
        }

        // Check if it's a built-in function
        if (atomVal.type == ValueType::STRING) {
            std::string funcName = atomVal.strVal;
            if (funcName == "print") {
                return builtinPrint(args);
            } else if (funcName == "int") {
                return builtinInt(args);
            } else if (funcName == "float") {
                return builtinFloat(args);
            } else if (funcName == "str") {
                return builtinStr(args);
            } else if (funcName == "bool") {
                return builtinBool(args);
            }
        }

        // User-defined function
        // For now, return None
        return Value(ValueType::NONE);
    }

    return atomVal;
}

std::any EvalVisitor::visitTrailer(Python3Parser::TrailerContext *ctx) {
    return visitChildren(ctx);
}

std::any EvalVisitor::visitAtom(Python3Parser::AtomContext *ctx) {
    return std::any(eval(ctx));
}

Value EvalVisitor::eval(Python3Parser::AtomContext *ctx) {
    if (ctx->NAME()) {
        std::string name = ctx->NAME()->getText();
        // Check if it's a built-in function name
        if (name == "print" || name == "int" || name == "float" || name == "str" || name == "bool") {
            return Value(name); // Return as string to identify as built-in
        }
        return getVariable(name);
    } else if (ctx->NUMBER()) {
        std::string numStr = ctx->NUMBER()->getText();
        if (numStr.find('.') != std::string::npos) {
            return Value(std::stod(numStr));
        } else {
            return Value(BigInt(numStr));
        }
    } else if (ctx->STRING().size() > 0) {
        // Concatenate string literals
        std::string result;
        for (auto strToken : ctx->STRING()) {
            std::string str = strToken->getText();
            // Remove quotes
            if (str.size() >= 2 && (str[0] == '"' || str[0] == '\'')) {
                str = str.substr(1, str.size() - 2);
            }
            result += str;
        }
        return Value(result);
    } else if (ctx->NONE()) {
        return Value(ValueType::NONE);
    } else if (ctx->TRUE()) {
        return Value(true);
    } else if (ctx->FALSE()) {
        return Value(false);
    } else if (ctx->OPEN_PAREN() && ctx->test()) {
        // Parenthesized expression
        return eval(ctx->test());
    } else if (ctx->format_string()) {
        std::any result = visit(ctx->format_string());
        try {
            return std::any_cast<Value>(result);
        } catch (const std::bad_any_cast &) {
            return Value();
        }
    }
    return Value();
}

std::any EvalVisitor::visitFormat_string(Python3Parser::Format_stringContext *ctx) {
    std::string result;
    auto formatLiterals = ctx->FORMAT_STRING_LITERAL();
    auto testlists = ctx->testlist();

    size_t literalIdx = 0, exprIdx = 0;
    for (size_t i = 0; i < formatLiterals.size() + testlists.size(); i++) {
        if (i % 2 == 0 && literalIdx < formatLiterals.size()) {
            // String literal part
            std::string lit = formatLiterals[literalIdx]->getText();
            result += lit;
            literalIdx++;
        } else if (exprIdx < testlists.size()) {
            // Expression part
            Value exprVal = eval(testlists[exprIdx]);
            result += exprVal.toString();
            exprIdx++;
        }
    }
    return std::any(Value(result));
}

std::any EvalVisitor::visitTestlist(Python3Parser::TestlistContext *ctx) {
    return std::any(eval(ctx));
}

Value EvalVisitor::eval(Python3Parser::TestlistContext *ctx) {
    auto tests = ctx->test();
    if (tests.size() == 1) {
        return eval(tests[0]);
    } else {
        // Tuple
        Value tupleVal(ValueType::TUPLE);
        for (auto test : tests) {
            tupleVal.tupleVal.push_back(eval(test));
        }
        return tupleVal;
    }
}

std::any EvalVisitor::visitArglist(Python3Parser::ArglistContext *ctx) {
    return visitChildren(ctx);
}

std::any EvalVisitor::visitArgument(Python3Parser::ArgumentContext *ctx) {
    return visitChildren(ctx);
}

// ==================== Built-in Functions ====================

Value EvalVisitor::builtinPrint(const std::vector<Value> &args) {
    for (size_t i = 0; i < args.size(); i++) {
        if (i > 0) std::cout << " ";
        std::cout << args[i].toString();
    }
    std::cout << std::endl;
    return Value(ValueType::NONE);
}

Value EvalVisitor::builtinInt(const std::vector<Value> &args) {
    if (args.size() != 1) throw std::runtime_error("int() takes exactly one argument");
    return Value(args[0].toInt());
}

Value EvalVisitor::builtinFloat(const std::vector<Value> &args) {
    if (args.size() != 1) throw std::runtime_error("float() takes exactly one argument");
    return Value(args[0].toFloat());
}

Value EvalVisitor::builtinStr(const std::vector<Value> &args) {
    if (args.size() != 1) throw std::runtime_error("str() takes exactly one argument");
    return Value(args[0].toString());
}

Value EvalVisitor::builtinBool(const std::vector<Value> &args) {
    if (args.size() != 1) throw std::runtime_error("bool() takes exactly one argument");
    return Value(args[0].toBool());
}
