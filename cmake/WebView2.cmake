# Microsoft's component for showing web pages inside a window. Windows 11 includes the component;
# this gets the files needed to build with it from Microsoft's NuGet package.
include(FetchContent)
FetchContent_Declare(webview2_package
  URL https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.4443.33/microsoft.web.webview2.1.0.4443.33.nupkg
  URL_HASH SHA256=a570cb0767db31c525040c4f889aa32cedbd71ff92d5fc2e0e98b85f9530d44b
  DOWNLOAD_NAME webview2.zip)
FetchContent_MakeAvailable(webview2_package)

add_library(webview2 INTERFACE)
target_include_directories(webview2 SYSTEM INTERFACE ${webview2_package_SOURCE_DIR}/build/native/include)
target_link_libraries(webview2 INTERFACE
  ${webview2_package_SOURCE_DIR}/build/native/x64/WebView2LoaderStatic.lib version)
