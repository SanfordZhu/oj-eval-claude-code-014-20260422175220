#pragma once
#ifndef PYTHON_INTERPRETER_EVALVISITOR_H
#define PYTHON_INTERPRETER_EVALVISITOR_H

#include "Python3ParserBaseVisitor.h"
#include <any>
#include <string>
#include <map>
#include <vector>
#include <stack>
#include <stdexcept>
#include <sstream>
#include <iostream>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <memory>

// Big integer with arbitrary precision
class BigInt {
public:
    std::vector<int> digits; // little-endian, base 10
    bool negative = false;

    BigInt() : digits(1, 0), negative(false) {}
    BigInt(int64_t n);
    BigInt(const std::string &s);

    std::string toString() const;
    bool isZero() const { return digits.size() == 1 && digits[0] == 0; }

    friend BigInt operator+(const BigInt &a, const BigInt &b);
    friend BigInt operator-(const BigInt &a, const BigInt &b);
    friend BigInt operator*(const BigInt &a, const BigInt &b);
    friend BigInt operator/(const BigInt &a, const BigInt &b); // floor division
    friend BigInt operator%(const BigInt &a, const BigInt &b);
    friend bool operator==(const BigInt &a, const BigInt &b);
    friend bool operator<(const BigInt &a, const BigInt &b);
    friend bool operator>(const BigInt &a, const BigInt &b);
    friend bool operator<=(const BigInt &a, const BigInt &b);
    friend bool operator>=(const BigInt &a, const BigInt &b);
    friend bool operator!=(const BigInt &a, const BigInt &b);

    BigInt operator-() const;

    static BigInt abs(const BigInt &a);
    static BigInt divmod(const BigInt &a, const BigInt &b, BigInt &remainder);
};

// Value types supported by the interpreter
enum class ValueType {
    NONE,
    BOOL,
    INT,
    FLOAT,
    STRING,
    TUPLE
};

struct Value {
    ValueType type = ValueType::NONE;

    // Only one of these is active based on type
    bool boolVal = false;
    BigInt intVal;
    double floatVal = 0.0;
    std::string strVal;
    std::vector<Value> tupleVal;

    Value() : type(ValueType::NONE) {}
    Value(ValueType t) : type(t) {}
    Value(bool b) : type(ValueType::BOOL), boolVal(b) {}
    Value(const BigInt &i) : type(ValueType::INT), intVal(i) {}
    Value(int64_t i) : type(ValueType::INT), intVal(i) {}
    Value(double f) : type(ValueType::FLOAT), floatVal(f) {}
    Value(const std::string &s) : type(ValueType::STRING), strVal(s) {}
    Value(const char *s) : type(ValueType::STRING), strVal(s) {}

    std::string toString() const;
    bool toBool() const;
    double toFloat() const;
    BigInt toInt() const;
};

// Exception for control flow
struct ReturnException : public std::exception {
    Value value;
    ReturnException(const Value &v) : value(v) {}
};

struct BreakException : public std::exception {};
struct ContinueException : public std::exception {};

class EvalVisitor : public Python3ParserBaseVisitor {
public:
    // Scope: maps variable name -> Value
    using Scope = std::map<std::string, Value>;

    EvalVisitor();

    // Override all visitor methods
    std::any visitFile_input(Python3Parser::File_inputContext *ctx) override;
    std::any visitFuncdef(Python3Parser::FuncdefContext *ctx) override;
    std::any visitParameters(Python3Parser::ParametersContext *ctx) override;
    std::any visitTypedargslist(Python3Parser::TypedargslistContext *ctx) override;
    std::any visitTfpdef(Python3Parser::TfpdefContext *ctx) override;
    std::any visitStmt(Python3Parser::StmtContext *ctx) override;
    std::any visitSimple_stmt(Python3Parser::Simple_stmtContext *ctx) override;
    std::any visitSmall_stmt(Python3Parser::Small_stmtContext *ctx) override;
    std::any visitExpr_stmt(Python3Parser::Expr_stmtContext *ctx) override;
    std::any visitAugassign(Python3Parser::AugassignContext *ctx) override;
    std::any visitFlow_stmt(Python3Parser::Flow_stmtContext *ctx) override;
    std::any visitBreak_stmt(Python3Parser::Break_stmtContext *ctx) override;
    std::any visitContinue_stmt(Python3Parser::Continue_stmtContext *ctx) override;
    std::any visitReturn_stmt(Python3Parser::Return_stmtContext *ctx) override;
    std::any visitCompound_stmt(Python3Parser::Compound_stmtContext *ctx) override;
    std::any visitIf_stmt(Python3Parser::If_stmtContext *ctx) override;
    std::any visitWhile_stmt(Python3Parser::While_stmtContext *ctx) override;
    std::any visitSuite(Python3Parser::SuiteContext *ctx) override;
    std::any visitTest(Python3Parser::TestContext *ctx) override;
    std::any visitOr_test(Python3Parser::Or_testContext *ctx) override;
    std::any visitAnd_test(Python3Parser::And_testContext *ctx) override;
    std::any visitNot_test(Python3Parser::Not_testContext *ctx) override;
    std::any visitComparison(Python3Parser::ComparisonContext *ctx) override;
    std::any visitComp_op(Python3Parser::Comp_opContext *ctx) override;
    std::any visitArith_expr(Python3Parser::Arith_exprContext *ctx) override;
    std::any visitAddorsub_op(Python3Parser::Addorsub_opContext *ctx) override;
    std::any visitTerm(Python3Parser::TermContext *ctx) override;
    std::any visitMuldivmod_op(Python3Parser::Muldivmod_opContext *ctx) override;
    std::any visitFactor(Python3Parser::FactorContext *ctx) override;
    std::any visitAtom_expr(Python3Parser::Atom_exprContext *ctx) override;
    std::any visitTrailer(Python3Parser::TrailerContext *ctx) override;
    std::any visitAtom(Python3Parser::AtomContext *ctx) override;
    std::any visitFormat_string(Python3Parser::Format_stringContext *ctx) override;
    std::any visitTestlist(Python3Parser::TestlistContext *ctx) override;
    std::any visitArglist(Python3Parser::ArglistContext *ctx) override;
    std::any visitArgument(Python3Parser::ArgumentContext *ctx) override;

private:
    // Global scope (accessible everywhere)
    Scope globalScope;

    // Stack of local scopes (one per function call)
    std::vector<Scope> localScopeStack;

    // Function definitions: name -> (paramNames, defaultValues, body context)
    struct FuncDef {
        std::vector<std::string> paramNames;
        std::vector<Value> defaultValues; // empty if no default
        Python3Parser::SuiteContext *body = nullptr;
    };
    std::map<std::string, FuncDef> functions;

    // Get current scope (local if in function, else global)
    Scope &currentScope();
    const Scope &currentScope() const;

    // Look up variable: local first, then global
    Value getVariable(const std::string &name) const;
    void setVariable(const std::string &name, const Value &val);

    // Push/pop local scope
    void pushScope();
    void popScope();

    // Built-in functions
    Value builtinPrint(const std::vector<Value> &args);
    Value builtinInt(const std::vector<Value> &args);
    Value builtinFloat(const std::vector<Value> &args);
    Value builtinStr(const std::vector<Value> &args);
    Value builtinBool(const std::vector<Value> &args);

    // Helper: evaluate expression and return Value
    Value eval(Python3Parser::TestContext *ctx);
    Value eval(Python3Parser::TestlistContext *ctx);
    Value eval(Python3Parser::Or_testContext *ctx);
    Value eval(Python3Parser::And_testContext *ctx);
    Value eval(Python3Parser::Not_testContext *ctx);
    Value eval(Python3Parser::ComparisonContext *ctx);
    Value eval(Python3Parser::Arith_exprContext *ctx);
    Value eval(Python3Parser::TermContext *ctx);
    Value eval(Python3Parser::FactorContext *ctx);
    Value eval(Python3Parser::Atom_exprContext *ctx);
    Value eval(Python3Parser::AtomContext *ctx);

    // Implicit type conversion for binary operations
    static Value implicitConvert(const Value &a, const Value &b);
    static Value promoteToFloat(const Value &v);
};

#endif//PYTHON_INTERPRETER_EVALVISITOR_H
