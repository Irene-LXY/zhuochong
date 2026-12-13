#include "desktop_services.hpp"
#include <windows.h>
#include <winhttp.h>
#include <memory>
namespace catmate::simulator {
std::string httpsGet(const std::string& host,const std::string& path) {
    using Handle=std::unique_ptr<void,decltype(&WinHttpCloseHandle)>;
    Handle client(WinHttpOpen(L"CatMate/1",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0),WinHttpCloseHandle);
    if(!client)return {};
    WinHttpSetTimeouts(client.get(),5000,5000,8000,8000);
    const std::wstring hostname(host.begin(),host.end()),route(path.begin(),path.end());
    Handle conn(WinHttpConnect(client.get(),hostname.c_str(),INTERNET_DEFAULT_HTTPS_PORT,0),WinHttpCloseHandle);
    if(!conn)return {};
    Handle req(WinHttpOpenRequest(conn.get(),L"GET",route.c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE),WinHttpCloseHandle);
    DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if(!req||!WinHttpSetOption(req.get(),WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy))
       ||!WinHttpSendRequest(req.get(),nullptr,0,nullptr,0,0,0)||!WinHttpReceiveResponse(req.get(),nullptr))return {};
    DWORD status=0,size=sizeof(status);
    if(!WinHttpQueryHeaders(req.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&size,nullptr)||status!=200)return {};
    std::string body;
    char buf[2048];DWORD n=0;
    while(WinHttpReadData(req.get(),buf,sizeof(buf),&n)){
        if(n==0)return body;
        if(n>65536-body.size())return {};
        body.append(buf,n);
    }
    return {};
}
}
