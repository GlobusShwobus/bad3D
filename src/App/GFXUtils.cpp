#include "App/GFXUtils.h"

#include <string>
#include <stdexcept>

void execute_and_test_hresult(HRESULT hr)
{
	// TODO:: add maybe a message box
	// TODO:: add maybe a stack trace
	LPVOID lpMsgBuf = nullptr;
	DWORD error_code = static_cast<DWORD>(hr);

	DWORD len = FormatMessageA(
		FORMAT_MESSAGE_ALLOCATE_BUFFER |
		FORMAT_MESSAGE_FROM_SYSTEM |
		FORMAT_MESSAGE_IGNORE_INSERTS,
		NULL,
		error_code,
		MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
		(LPSTR)&lpMsgBuf,
		0, NULL
	);

	if (len == 0 || lpMsgBuf == nullptr)
		throw std::runtime_error("unknown error (code " + std::to_string(error_code) + ")");

	std::string msg((LPSTR)lpMsgBuf);
	LocalFree(lpMsgBuf);
	throw std::runtime_error(msg);
}