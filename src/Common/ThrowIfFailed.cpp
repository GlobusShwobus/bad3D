#include "Graphics/Common/ThrowIfFailed.h"

#include <format>
#include <stdexcept>
#include <string>

static std::string DescribeHResult(HRESULT hr)
{
	char* buffer = nullptr;

	const DWORD len = FormatMessageA(
		FORMAT_MESSAGE_ALLOCATE_BUFFER |
		FORMAT_MESSAGE_FROM_SYSTEM |
		FORMAT_MESSAGE_IGNORE_INSERTS,
		nullptr,
		static_cast<DWORD>(hr),
		0, // default language lookup
		reinterpret_cast<LPSTR>(&buffer),
		0, nullptr);

	if (len == 0)
		return "No system description available";

	std::string text(buffer, len);
	LocalFree(buffer);

	// Windows messages usually end with "\r\n"
	while (!text.empty() && (text.back() == '\r' || text.back() == '\n' || text.back() == ' '))
		text.pop_back();

	return text;
}

void ThrowHResult(HRESULT hr, const std::source_location& loc)
{
	const std::string msg = std::format(
		"HRESULT 0x{:08X}: {}\n\nFile: {}\nLine: {}\nFunction: {}",
		static_cast<unsigned long>(hr),
		DescribeHResult(hr),
		loc.file_name(),
		loc.line(),
		loc.function_name());

	// Also show it in the Visual Studio Output window
	OutputDebugStringA((msg + "\n").c_str());

	throw std::runtime_error(msg);
}