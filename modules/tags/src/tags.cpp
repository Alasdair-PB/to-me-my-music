#include "tags/tags.h"

#include "platform/check.h"
#include "platform/text_encoding.h"

#include <windows.h>
#include <initguid.h> // Before propkey.h, so that it defines the names below
#include <propsys.h>
#include <propvarutil.h>
#include <shobjidl.h>
#include <propkey.h> // After the types it uses
#include <wrl/client.h>

#include <charconv>
#include <cstdint>
#include <stdexcept>

namespace to_me_my_music::tags {
namespace {

using Microsoft::WRL::ComPtr;
using platform::check;

constexpr char write_message[] = "Could not change the song's details. Another program may be using the file.";

enum class Kind { text, list, number };

struct Property {
    Field field;
    const PROPERTYKEY& key;
    Kind kind;
};

const Property properties[] = {
    {Field::title, PKEY_Title, Kind::text},
    {Field::artist, PKEY_Music_Artist, Kind::list},
    {Field::album, PKEY_Music_AlbumTitle, Kind::text},
    {Field::album_artist, PKEY_Music_AlbumArtist, Kind::text},
    {Field::track, PKEY_Music_TrackNumber, Kind::number},
    {Field::year, PKEY_Media_Year, Kind::number},
    {Field::genre, PKEY_Music_Genre, Kind::list},
};

// A value that Windows allocated.
struct Value {
    Value() { PropVariantInit(&data); }
    ~Value() { PropVariantClear(&data); }
    Value(const Value&) = delete;
    Value& operator=(const Value&) = delete;

    PROPVARIANT data;
};

ComPtr<IPropertyStore> open_store(const std::filesystem::path& file, GETPROPERTYSTOREFLAGS flags, HRESULT& result)
{
    ComPtr<IPropertyStore> store;
    result = SHGetPropertyStoreFromParsingName(file.c_str(), nullptr, flags, IID_PPV_ARGS(&store));
    return store;
}

std::wstring read_text(IPropertyStore* store, const PROPERTYKEY& key)
{
    Value value;
    wchar_t* text = nullptr;
    if (FAILED(store->GetValue(key, &value.data)) || value.data.vt == VT_EMPTY
        || FAILED(PropVariantToStringAlloc(value.data, &text))) {
        return L"";
    }
    const std::wstring result = text;
    CoTaskMemFree(text);
    return result;
}

std::uint32_t read_number(const std::wstring& text)
{
    const std::string digits = platform::to_utf8(text);
    std::uint32_t number = 0;
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), number);
    if (error != std::errc() || end != digits.data() + digits.size()) {
        throw std::runtime_error("The track number and year must be whole numbers.");
    }
    return number;
}

HRESULT set_value(Value& value, const std::wstring& text, Kind kind)
{
    switch (kind) {
    case Kind::number:
        return InitPropVariantFromUInt32(read_number(text), &value.data);
    case Kind::list:
        return InitPropVariantFromStringAsVector(text.c_str(), &value.data);
    default:
        return InitPropVariantFromString(text.c_str(), &value.data);
    }
}

} // namespace

std::wstring value_of(const Details& details, Field field)
{
    const auto found = details.find(field);
    return found == details.end() ? L"" : found->second;
}

Details read(const std::filesystem::path& file)
{
    Details details;
    HRESULT result = S_OK;
    if (const ComPtr<IPropertyStore> store = open_store(file, GPS_DEFAULT, result)) {
        for (const Property& property : properties) {
            details[property.field] = read_text(store.Get(), property.key);
        }
    }
    return details;
}

void write(const std::filesystem::path& file, const Details& changes)
{
    HRESULT result = S_OK;
    const ComPtr<IPropertyStore> store = open_store(file, GPS_READWRITE, result);
    check(result, write_message);
    for (const Property& property : properties) {
        const auto change = changes.find(property.field);
        if (change == changes.end()) {
            continue;
        }
        Value value; // Stays empty to remove the field.
        if (!change->second.empty()) {
            check(set_value(value, change->second, property.kind), write_message);
        }
        check(store->SetValue(property.key, value.data), write_message);
    }
    check(store->Commit(), write_message);
}

} // namespace to_me_my_music::tags
