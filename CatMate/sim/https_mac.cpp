#include "desktop_services.hpp"
#include <curl/curl.h>
#include <memory>
namespace catmate::simulator {
static size_t appendBody(char* data,size_t size,size_t count,void* user) {
    auto& body=*static_cast<std::string*>(user);
    size_t n=size*count;
    if(n>65536-body.size())return 0;
    body.append(data,n);return n;
}
std::string httpsGet(const std::string& host,const std::string& path) {
    const std::string url="https://"+host+path;
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> req(curl_easy_init(),curl_easy_cleanup);
    std::string body;
    if(!req)return {};
    curl_easy_setopt(req.get(),CURLOPT_URL,url.c_str());curl_easy_setopt(req.get(),CURLOPT_TIMEOUT,12L);
    curl_easy_setopt(req.get(),CURLOPT_NOSIGNAL,1L);curl_easy_setopt(req.get(),CURLOPT_FAILONERROR,1L);
    curl_easy_setopt(req.get(),CURLOPT_WRITEFUNCTION,appendBody);curl_easy_setopt(req.get(),CURLOPT_WRITEDATA,&body);
    long status=0;
    if(curl_easy_perform(req.get())!=CURLE_OK)return {};
    curl_easy_getinfo(req.get(),CURLINFO_RESPONSE_CODE,&status);
    return status==200?body:std::string{};
}
}
