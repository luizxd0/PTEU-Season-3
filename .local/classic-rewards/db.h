#pragma once
#include <windows.h>
#include <sql.h>
#include <sqlext.h>
#include <cstdio>
#include <cstring>
#pragma comment(lib,"odbc32.lib")
inline void report(const char* text){
    FILE* f=nullptr; if (!fopen_s(&f,"ClassicLocal.log","a")) {
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(f,"%04d-%02d-%02d %02d:%02d:%02d %s\n",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,text); fclose(f);
    }
}
struct Db {
    SQLHENV env=nullptr;
    SQLHDBC con=nullptr;
    SQLHSTMT stmt=nullptr;
    bool transaction=false; SQLLEN lenA=SQL_NTS,lenB=SQL_NTS;
    bool error(int type,SQLHANDLE handle) {
        SQLCHAR state[6]{}, msg[512]{}; SQLINTEGER code=0;
        SQLGetDiagRecA(type,handle,1,state,&code,msg,512,nullptr);
        char buf[128];sprintf_s(buf,"Database error %.5s (%ld)",state,code);report(buf);
        return false;
    }
    bool open(const char* ini=".\\server.ini"){
        char host[128]{},user[96]{},password[128]{},str[640]{};
        GetPrivateProfileStringA("Database","Host","",host,sizeof host,ini);
        GetPrivateProfileStringA("Database","User","",user,sizeof user,ini);
        GetPrivateProfileStringA("Database","Password","",password,sizeof password,ini);
        if (!*host||!*user||!*password) return false;
        sprintf_s(str,"DRIVER={ODBC Driver 17 for SQL Server};SERVER=%s;DATABASE=UserDB;UID=%s;PWD=%s;Encrypt=No;TrustServerCertificate=Yes;APP=PristonLocal",host,user,password);
        SecureZeroMemory(password,sizeof password);
        if(!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_ENV,nullptr,&env)) ||
           !SQL_SUCCEEDED(SQLSetEnvAttr(env,SQL_ATTR_ODBC_VERSION,(void*)SQL_OV_ODBC3,0)) ||
           !SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_DBC,env,&con)))return false;
        SQLSetConnectAttr(con,SQL_LOGIN_TIMEOUT,(void*)4,0);
        auto result=SQLDriverConnectA(con,nullptr,(SQLCHAR*)str,SQL_NTS,nullptr,0,nullptr,SQL_DRIVER_NOPROMPT);
        SecureZeroMemory(str,sizeof str);
        if(!SQL_SUCCEEDED(result))return error(SQL_HANDLE_DBC,con);
        if(!SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_STMT,con,&stmt)))return false;
        SQLSetStmtAttr(stmt, SQL_ATTR_QUERY_TIMEOUT,(void*)5,0);
        return true;
    }
    bool begin(){return transaction=SQL_SUCCEEDED(SQLSetConnectAttr(con,SQL_ATTR_AUTOCOMMIT,(void*)SQL_AUTOCOMMIT_OFF,0));}
    bool finish(bool commit){
        SQLFreeStmt(stmt,SQL_CLOSE);
        if(!SQL_SUCCEEDED(SQLEndTran(SQL_HANDLE_DBC,con,commit?SQL_COMMIT:SQL_ROLLBACK)))return error(SQL_HANDLE_DBC,con);
        transaction=false;return true;
    }
    bool run(const char* sql,const char* a=nullptr,const char* b=nullptr){
        SQLFreeStmt(stmt,SQL_CLOSE); SQLFreeStmt(stmt,SQL_RESET_PARAMS);
        if(a && !SQL_SUCCEEDED(SQLBindParameter(stmt,1,SQL_PARAM_INPUT,SQL_C_CHAR,SQL_VARCHAR,32,0,(void*)a,32,&lenA)))return false;
        if(b && !SQL_SUCCEEDED(SQLBindParameter(stmt,2,SQL_PARAM_INPUT,SQL_C_CHAR,SQL_VARCHAR,32,0,(void*)b,32,&lenB)))return false;
        if(!SQL_SUCCEEDED(SQLExecDirectA(stmt,(SQLCHAR*)sql,SQL_NTS)))return error(SQL_HANDLE_STMT,stmt);
        return true;
    }
    bool row(){return SQL_SUCCEEDED(SQLFetch(stmt));}
    int number(int col){int n=0;SQLLEN len=0;return SQL_SUCCEEDED(SQLGetData(stmt,col,SQL_C_SLONG,&n,4,&len))?n:0;}
    ~Db(){
        if(transaction)finish(false);
        if(stmt)SQLFreeHandle(SQL_HANDLE_STMT,stmt);
        if(con){SQLDisconnect(con);SQLFreeHandle(SQL_HANDLE_DBC,con);}
        if(env)SQLFreeHandle(SQL_HANDLE_ENV,env);
    }
};



