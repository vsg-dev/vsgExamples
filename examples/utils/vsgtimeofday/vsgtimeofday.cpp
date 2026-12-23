#include <vsg/all.h>

#ifdef vsgXchange_FOUND
#    include <vsgXchange/all.h>
#endif

#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>

namespace vsg
{

struct DateTime
{
    int16_t year = 1970;
    int8_t month = 1; // 1..12
    int8_t day = 1; // 1..31

    unsigned int zone : 10 = 0; // 0..1023 enough for std::std::chrono::get_tzdb()

    int hour : 6 = 0; // 0..23
    int8_t minute = 0; // 0..59
    int8_t second = 0; // 0..59
};

using DateTimeValue = vsg::Value<DateTime>;

std::ostream& operator << (std::ostream& out, const DateTime& dateTime)
{
    out<<"{"<<std::endl;
    out<<"   year "<<dateTime.year <<std::endl;
    out<<"   month "<<int(dateTime.month) <<std::endl;
    out<<"   day "<<int(dateTime.day) <<std::endl;
    out<<"   hour "<<int(dateTime.hour) <<std::endl;
    out<<"   minute "<<int(dateTime.minute) <<std::endl;
    out<<"   second "<<int(dateTime.second) <<std::endl;
    out<<"}";
    return out;
}

DateTime getCurrentDateTime()
{
    DateTime dateTime;

    #if (__cpp_lib_chrono >= 201907L)
    const std::chrono::time_point now{std::chrono::system_clock::now()};

    const std::chrono::year_month_day ymd{std::chrono::floor<std::chrono::days>(now)};
    dateTime.year = static_cast<int>(ymd.year());
    dateTime.month = static_cast<unsigned>(ymd.month());
    dateTime.day = static_cast<unsigned>(ymd.day());

    std::chrono::hh_mm_ss hms{now - std::chrono::floor<std::chrono::days>(now)};
    dateTime.hour = hms.hours().count();
    dateTime.minute = hms.minutes().count();
    dateTime.second = hms.seconds().count();

    #endif

    return dateTime;
}


DateTime getCurrentDateTime2()
{
    DateTime dateTime;

    std::time_t time_since_epoch = std::time(nullptr);
    std::tm* time_calander = gmtime(&time_since_epoch) ;

    dateTime.year = 1900 + time_calander->tm_year;
    dateTime.month = 1 + time_calander->tm_mon;
    dateTime.day = time_calander->tm_mday;
    dateTime.hour = time_calander->tm_hour;
    dateTime.minute = time_calander->tm_min;
    dateTime.second = time_calander->tm_sec;

    return dateTime;
}

}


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
    auto dateTime2 = vsg::getCurrentDateTime2();

    auto dateTimeValue = vsg::DateTimeValue::create(vsg::getCurrentDateTime());

    std::cout<<"dateTime = "<<dateTime<<std::endl;
    std::cout<<"dateTime2 = "<<dateTime2<<std::endl;
    std::cout<<"dateTimeValue = "<<dateTimeValue->value()<<std::endl;

    return 0;
}
