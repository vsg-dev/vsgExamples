#include <vsg/all.h>

#ifdef vsgXchange_FOUND
#    include <vsgXchange/all.h>
#endif

#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>
#include <iomanip>


int main(int argc, char** argv)
{
    std::cout<<"__cpp_lib_chrono = "<<__cpp_lib_chrono<<std::endl;

    if (__cpp_lib_chrono >= 202306L) std::cout<<"We have C++26 chrono features"<<std::endl;
    else if (__cpp_lib_chrono >= 201907L) std::cout<<"We have C++20 chrono features"<<std::endl;
    else std::cout<<"We have C++17 chrono features"<<std::endl;

#if (__cpp_lib_chrono >= 201907L)
    // C++ 20 features
    auto now = std::chrono::system_clock::now();
    std::cout<<"UTC = "<<now<<std::endl;
    std::cout<<"local = "<<std::chrono::current_zone()->to_local(now)<<std::endl;
    auto ymd = std::chrono::year_month_day(std::chrono::floor<std::chrono::days>(now));
    std::cout << "year_month_day = " << ymd << '\n';
    std::cout << "sizeof(year_month_day) = " << sizeof(ymd) << '\n';
    std::cout << "sizeof(vsg::DateTime) = " << sizeof(vsg::DateTime) << '\n';

    size_t zones_size = std::chrono::get_tzdb().zones.size();

    size_t zone_index = 0;
    for(const auto& zone : std::chrono::get_tzdb().zones)
    {
        if (zone==*std::chrono::current_zone()) break;
        else ++zone_index;
    }

    std::cout << "All available time zones: zones.size() = "<<zones_size<<std::endl;
    std::cout << std::chrono::current_zone()->name() << '\n';
    std::cout << "zone_index = "<<zone_index << '\n';
    std::cout << "std::chrono::get_tzdb().zones[zone_index] = "<<std::chrono::get_tzdb().zones[zone_index].name() << '\n';

#if 0
    for (auto& tz : std::chrono::get_tzdb().zones)
        std::cout << tz.name() << '\n';

    std::cout << "\nAll time zone links:\n";
    for (auto& tz : std::chrono::get_tzdb().links)
        std::cout << tz.name() << '\n';

    std::cout << "\nMy time zone:\n";
    std::cout << std::chrono::current_zone()->name() << '\n';
#endif

#endif


    auto dateTime = vsg::getCurrentDateTime();
    auto dateTimeValue = vsg::DateTimeValue::create(vsg::getCurrentDateTime());

    std::cout<<"dateTime = "<<dateTime<<std::endl;
    std::cout<<"dateTimeValue = "<<dateTimeValue->value()<<std::endl;
    std::cout<<"julianDate = "<<std::setprecision(16)<<vsg::julianDate(dateTimeValue->value())<<std::endl;
    std::cout<<"julianDate = "<<std::setprecision(16)<<static_cast<float>(vsg::julianDate(dateTimeValue->value()))<<std::endl;

    double wholeDay = std::floor(vsg::julianDate(dateTimeValue->value()));
    double partDay = vsg::julianDate(dateTimeValue->value()) - wholeDay;

    std::cout<<"wholeDay = " << wholeDay << ", float = "<<static_cast<float>(wholeDay)<<std::endl;
    std::cout<<"partDay = " << partDay << ", float = "<<static_cast<float>(partDay)<<std::endl;
    std::cout<<"years = " << wholeDay/365.25 << ", float = "<<static_cast<float>(wholeDay/365.25)<<std::endl;

    return 0;
}
