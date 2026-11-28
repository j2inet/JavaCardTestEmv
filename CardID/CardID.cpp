
#include <iostream>
#include <memory>
#include <vector>
#include <map>
#include <string>
#include <Windows.h>
#include <thread>
#include "AIDInfo.h"
#include "APDU.h"
#include "TvlName.h"


#pragma comment (lib, "winscard.lib")


struct  HANDLECloser
{
public:
	void operator()(const HANDLE handle) const
	{
		if (handle != INVALID_HANDLE_VALUE && handle != 0)
		{
			CloseHandle(handle);
		}
	}
};


void InitConsole()
{
	std::wcout << L"Console Initialized." << std::endl;
}

class ANSIColors
{
public:
	static const std::wstring Reset ;
	const static std::wstring Red;
	static const std::wstring Yellow;
	static const std::wstring Green;
	static const std::wstring Blue;
	static const std::wstring Cyan;
	static const std::wstring Purple;
	static const std::wstring White;
};

const std::wstring ANSIColors::Reset = L"\033[0m";
const std::wstring ANSIColors::Red = L"\033[31m";
const std::wstring ANSIColors::Yellow = L"\033[33m";
const std::wstring ANSIColors::Green = L"\033[32m";
const std::wstring ANSIColors::Blue = L"\033[34m";
const std::wstring ANSIColors::Cyan = L"\033[36m";
const std::wstring ANSIColors::Purple = L"\033[35m";

const std::wstring ANSIColors::White = L"\033[37m";



struct TlvNode
{
	UINT32 tag = {};
	bool isConstructed = false;
	std::vector<uint8_t> value;
	std::vector<TlvNode> children;
};

void PrintNode(const TlvNode& node, int depth = 0) {
	std::wstring indent(depth * 2, L' '); // Indentation for nested nodes
	std::wcout << indent << L"Tag: ";
	if(TvlLabels.contains(node.tag))
	{
		std::wcout << TvlLabels.find(node.tag)->second;
	} 
	else 
	{
		std::wcout << std::hex << node.tag;
	}
	std::wcout << std::dec << (node.isConstructed ? L" (Constructed)" : L" (Primitive)") << std::endl;
	std::wcout << indent << L"Value: ";
	for (const auto& byte : node.value) {
		std::wcout << std::hex << static_cast<int>(byte) << L" ";
	}
	std::wcout << std::dec << std::endl;
	// Recursively print children if this is a Constructed tag
	for (const auto& child : node.children) {
		PrintNode(child, depth + 1);
	}
}

class BerTlvParser {
public:
	static std::vector<TlvNode> parse(std::vector<uint8_t> data) {
		std::vector<TlvNode> nodes;
		size_t offset = 0;

		while (offset < data.size()) {
			// Skip padding bytes (0x00 or 0xFF) allowed between TLV objects
			if (data[offset] == 0x00 || data[offset] == 0xFF) {
				offset++;
				continue;
			}

			TlvNode node;

			// 1. Parse Tag (1 to 4 bytes)
			uint8_t firstByte = data[offset++];
			node.isConstructed = (firstByte & 0x20) != 0; // Bit 6 indicates constructed
			node.tag = firstByte;

			// If bits 5-1 are all 1s (0x1F), tag continues into subsequent bytes
			if ((firstByte & 0x1F) == 0x1F) {
				do {
					if (offset >= data.size()) {
						throw std::runtime_error("Unexpected end of data while parsing multi-byte tag");
					}
					uint8_t nextByte = data[offset++];
					node.tag = (node.tag << 8) | nextByte;
					if ((nextByte & 0x80) == 0) break; // Bit 8 == 0 means last tag byte
				} while (true);
			}

			// 2. Parse Length (Short form or Long form)
			if (offset >= data.size()) {
				throw std::runtime_error("Unexpected end of data while parsing length");
			}

			uint8_t lenByte = data[offset++];
			size_t length = 0;

			if ((lenByte & 0x80) == 0) {
				// Short form: length is 0..127
				length = lenByte;
			}
			else {
				// Long form: lower 7 bits tell how many subsequent bytes encode the length
				size_t numLenBytes = lenByte & 0x7F;
				if (numLenBytes == 0 || numLenBytes > sizeof(size_t) || offset + numLenBytes > data.size()) {
					throw std::runtime_error("Invalid or unsupported TLV length encoding");
				}
				for (size_t i = 0; i < numLenBytes; ++i) {
					length = (length << 8) | data[offset++];
				}
			}

			// 3. Extract Value
			if (offset + length > data.size()) {
				throw std::runtime_error("TLV value length exceeds remaining buffer size");
			}

			node.value = std::vector<uint8_t>(data.begin()+offset, data.begin()+offset+length);
			offset += length;

			// 4. Recursively parse children if this is a Constructed tag
			if (node.isConstructed) {
				node.children = parse(node.value);
			}

			nodes.push_back(std::move(node));
		}

		return nodes;
	}
};

class APDUResponse
{
public:
	APDUResponse(std::vector<uint8_t> data);
	const bool success();
	const bool moreDataExpected();
	const byte lengthExpected();
	const std::vector<uint8_t> responseData();
	const byte sw1();
	const byte sw2();
	const bool isSuccess() { return (data.size() >= 2) && (data[data.size() - 2] == 0x90); }
private:
	std::vector<uint8_t> data;
};

APDUResponse::APDUResponse(std::vector<uint8_t> data)
{
	if (data.size() < 2)
	{
		throw std::invalid_argument("APDUResponse data must be at least 2 bytes long.");
	}
	this->data = data;
}

const bool APDUResponse::success()
{
	return (sw1() == 0x90 && sw2() == 0x00);
}

const bool APDUResponse::moreDataExpected()
{
	return (sw1() == 0x61);
}

const uint8_t APDUResponse::lengthExpected()
{
	return sw2();
}

const std::vector<uint8_t> APDUResponse::responseData()
{
	auto returnData = std::vector<uint8_t>(data.begin(), data.end() - 2);
	return returnData;
}

const uint8_t APDUResponse::sw1()
{
	return data[data.size() - 2]; 
}

const byte APDUResponse::sw2()
{
	return data[data.size() - 1];
}	


class ReaderWorker
{
public:
	ReaderWorker(const std::wstring& readerName) : m_readerName(readerName) {}
	void Start()
	{
		m_thread = std::thread(ReaderWorker::SetupRun, this);

		// Implement the logic to interact with the smart card reader here
	}

	void RequestStop()
	{
		stopRequested = true;
		if (m_hContext != 0)
		{
			SCardCancel(m_hContext);
		}
	}

	void Stop() {
		RequestStop();
		Join();
	}

private:
	std::wstring m_readerName;
	std::thread m_thread;
	SCARDCONTEXT m_hContext = { 0 };
	bool stopRequested = false;
	LONG CARD_POLL_MS = 500; // Polling interval in milliseconds
	DWORD m_activeProtocol = 0;


	const void PrintAdpuError(DWORD errorCode)
	{
		if (errorCode == 0x9000)
		{
			std::wcout << ANSIColors::Green << L"APDU command executed successfully." << ANSIColors::Reset << std::endl;
		}
		if (ApduErrorNameMap.contains(errorCode))
		{
			std::wcout << ANSIColors::Red << L"Error: " << ApduErrorNameMap.find(errorCode)->second << ANSIColors::Reset << std::endl;
			return;
		}
		std::wcout << ANSIColors::Red << L"Error: " << errorCode << ANSIColors::Reset << std::endl;
	}

	const void PrintSCardError(LONG errorCode)
	{


		switch (errorCode)
		{
		case SCARD_E_COMM_DATA_LOST:
			std::wcout << ANSIColors::Red << L"SCARD_E_COMM_DATA_LOST" << ANSIColors::Reset << std::endl;
			break;
		case SCARD_E_NOT_TRANSACTED:
			std::wcout << ANSIColors::Red << L"SCARD_E_NOT_TRANSACTED" << ANSIColors::Reset << std::endl;
			break;
		case SCARD_E_INSUFFICIENT_BUFFER:
			std::wcout << ANSIColors::Red << L"Error: Insufficient buffer." << ANSIColors::Reset << std::endl;
			break;
		case SCARD_E_CANCELLED:
			std::wcout << ANSIColors::Yellow << L"Reader " << m_readerName << L" polling cancelled." << ANSIColors::Reset << std::endl;
			break;
		case SCARD_E_SERVICE_STOPPED:
			std::wcout << ANSIColors::Red << L"Error: Smart Card service has stopped." << ANSIColors::Reset << std::endl;
			break;
		case SCARD_E_UNKNOWN_READER:
			std::wcout << ANSIColors::Red << L"Error: Unknown reader." << ANSIColors::Reset << std::endl;
			break;
		case SCARD_E_NO_READERS_AVAILABLE:
			std::wcout << ANSIColors::Red << L"Error: No smart card readers available." << ANSIColors::Reset << std::endl;
			break;
		case SCARD_E_NO_SERVICE:
			std::wcout << ANSIColors::Red << L"Error: Smart Card service is not running." << ANSIColors::Reset << std::endl;
			break;
		case SCARD_E_INVALID_PARAMETER:
			std::wcout << ANSIColors::Red << L"Error: Invalid parameter." << ANSIColors::Reset << std::endl;
			break;
		case SCARD_E_INVALID_VALUE:
			std::wcout << ANSIColors::Red << L"Error: Invalid value." << ANSIColors::Reset << std::endl;
			break;
		default:
			std::wcout << ANSIColors::Red << L"Error: Unknown error." << ANSIColors::Reset << std::endl;
			break;
		}
		std::wcout << ANSIColors::Red << L"Error: " << errorCode << ANSIColors::Reset << std::endl;
	}

	APDUResponse APDUTransmit(SCARDHANDLE hCard, APDU& command)
	{		
		std::vector<uint8_t> commandData;
		std::vector<uint8_t> responseBuffer(255); // Max APDU response size is 256 bytes + 2 bytes for SW1 and SW2		
		std::vector<uint8_t> fullResponseData;
		bool retry = false;
		LPCSCARD_IO_REQUEST pci = (m_activeProtocol == SCARD_PROTOCOL_T0) ? SCARD_PCI_T0 : SCARD_PCI_T1;
		APDU targetCommand(command);
		do {
			retry = false;
			responseBuffer.resize(258);
			DWORD responseLength = static_cast<DWORD>(responseBuffer.size());
			commandData = targetCommand.serialize();
			LONG result = SCardTransmit(hCard, pci, commandData.data(), static_cast<DWORD>(commandData.size()), nullptr, responseBuffer.data(), &responseLength);
			if (result != SCARD_S_SUCCESS)
			{
				PrintSCardError(result);
				return APDUResponse({});
			}
			responseBuffer.resize(responseLength);
			auto response = APDUResponse(responseBuffer);
			if (response.sw1() == 0x61 /*more data*/)
			{
				if(responseBuffer.size() > 2) 
				{
					fullResponseData.insert(fullResponseData.end(), responseBuffer.begin(), responseBuffer.end() - 2);
				}
				targetCommand = APDU(0x00, 0xc0, 0x00, 0x00, {}, response.sw2());
				continue;								
			}
			fullResponseData.insert(fullResponseData.end(), responseBuffer.begin(), responseBuffer.end());
			return APDUResponse(fullResponseData);
		} while (true);
	}

	std::wstring byteToHex(uint8_t byte) {
		constexpr wchar_t hexChars[] = L"0123456789ABCDEF";
		return { hexChars[(byte >> 4) & 0x0F], hexChars[byte & 0x0F] };
	}

	std::wstring DataToHex(std::vector<uint8_t> data, std::wstring_view separator = L"")
	{
		if (data.empty()) return L"";

		constexpr wchar_t hexChars[] = L"0123456789ABCDEF";
		std::wstring result;
		result.reserve(data.size() * (2 + separator.size()));

		for (size_t i = 0; i < data.size(); ++i) {
			if (i > 0 && !separator.empty()) {
				result.append(separator);
			}
			result.push_back(hexChars[(data[i] >> 4) & 0x0F]);
			result.push_back(hexChars[data[i] & 0x0F]);
		}
		return result;
	}

	std::wstring DataToString(std::vector<uint8_t> data)
	{
		//the vector has a series of ASCII codes. Convert those to a wstring
		int wide_size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, reinterpret_cast<char*>(data.data()), data.size(), nullptr, 0);
		if (wide_size == 0)
		{
			throw std::runtime_error("Failed to convert data to string.");
		}
		std::wstring result(wide_size, 0);
		int converted = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, reinterpret_cast<char*>(data.data()), data.size(), result.data(), wide_size);
		if (converted == 0)
		{
			throw std::runtime_error("Failed to convert data to string.");
		}
		return result;
	}

	void ProcessCustomApp(SCARDHANDLE hCard)
	{
		const std::vector<uint8_t> aidHex = { 0xA0, 0xB0, 0xC0, 0x00, 0x62, 0x03, 0x01, 0x0C, 0x01 };
		auto selectCommand = APDU::SelectApplication(aidHex);
		auto response = APDUTransmit(hCard, selectCommand);
		if (response.success())
		{
			std::wcout << ANSIColors::Green << L"Successfully selected custom AID." << ANSIColors::Reset << std::endl;
			std::wcout << ANSIColors::Cyan << DataToHex(response.responseData()) << ANSIColors::Reset << std::endl;
			auto parsedData = BerTlvParser::parse(response.responseData());
			for (const auto& node : parsedData) {
				PrintNode(node);
			}
			std::vector<APDU> targetCommandList = {
				APDU(0x00, 0x20, 0x00, 0x00,{}, 0),
				APDU(0x00, 0x7e, 0x00, 0x00,{}, 0)
			};
			for (APDU a : targetCommandList)
			{
				while (true)
				{
					auto response = APDUTransmit(hCard, a); // Read Record command)	
					if (response.sw1() == 0x6c) {
						a.setLE(response.sw2());
						continue;
					}

					std::wcout << DataToHex(response.responseData()) << std::endl;
					std::wcout << DataToString(response.responseData()) << std::endl;

					break;
				}
			}
		}
		else
		{
			std::wcout << ANSIColors::Red << L"Failed to select custom AID." << ANSIColors::Reset << std::endl;
			PrintAdpuError((response.sw1() << 8) | response.sw2());
		}
	}

	void ProcessCard()
	{
		std::wcout << ANSIColors::Blue << L"Processing card in reader: " << m_readerName << ANSIColors::Reset << std::endl;
		auto aidList = AIDInfo::getAIDList();
		SCARDHANDLE hCard;
		auto result = SCardConnectW(m_hContext, m_readerName.c_str(), SCARD_SHARE_SHARED, SCARD_PROTOCOL_T1 | SCARD_PROTOCOL_T0, &hCard, &m_activeProtocol);

		ProcessCustomApp(hCard);
		for (const auto& aidInfo : aidList)
		{
			//std::wcout << ANSIColors::Cyan << L"Checking AID: " << aidInfo->getName() << L" (" << aidInfo->getDescription() << L")" << ANSIColors::Reset << std::endl;
			auto aid = aidInfo->getAIDBytes();
			auto selectCommand = APDU::SelectApplication(aid);
			auto response = APDUTransmit(hCard, selectCommand);
			if(response.success())
			{
				std::wcout << ANSIColors::Green << L"Successfully selected AID: " << aidInfo->getName() << L" (" << aidInfo->getDescription() << L")" << ANSIColors::Reset << std::endl;
				std::wcout << ANSIColors::Cyan << DataToHex(response.responseData()) << ANSIColors::Reset << std::endl;;
				auto parsedData = BerTlvParser::parse(response.responseData());
				for (const auto& node : parsedData) {
					PrintNode(node);
				}
			}
		}
	}

	static void SetupRun(ReaderWorker* w)
	{
		w->Run();
	}

	void Run()
	{
		stopRequested = false;
		std::wcout << L"Starting worker for reader: " << m_readerName << std::endl;
		LONG result = SCardEstablishContext(SCARD_SCOPE_USER, nullptr, nullptr, &m_hContext);
		if (result != SCARD_S_SUCCESS)
		{
			std::wcout << ANSIColors::Red << L"Error: Failed to establish context for reader " << m_readerName << L". Error code: " << result << ANSIColors::Reset << std::endl;
			return;
		}
		SCARD_READERSTATE readerState = {};
		readerState.dwCurrentState = SCARD_STATE_UNAWARE;
		readerState.szReader = m_readerName.c_str();
		bool cardPresent = false;

		while (!stopRequested)
		{
			result = SCardGetStatusChangeW(m_hContext, CARD_POLL_MS, &readerState, 1);
			if (result == SCARD_E_TIMEOUT)
			{
				continue;
			}
			if (result == SCARD_E_CANCELLED)
			{
				PrintSCardError(result);
				break;
			}
			if (result != SCARD_S_SUCCESS)
			{
				PrintSCardError(result);
			}
			if (result != SCARD_S_SUCCESS)
			{
				std::wcout << ANSIColors::Red << L"Error: Failed to get status change for reader " << m_readerName << L". Error code: " << result << ANSIColors::Reset << std::endl;
				continue;
			}
			if (result == SCARD_S_SUCCESS)
			{
				if (readerState.dwEventState & SCARD_STATE_PRESENT && !cardPresent)
				{
					//Card was just inserted
					cardPresent = true;
					std::wcout << ANSIColors::Green << L"Card inserted in reader: " << m_readerName << ANSIColors::Reset << std::endl;
					if (readerState.dwEventState & SCARD_STATE_MUTE)
					{
						cardPresent = true;
						std::wcout << ANSIColors::Red << L"Card in reader " << m_readerName << L" is unresponsive." << ANSIColors::Reset << std::endl;
					}
					else
					{
						ProcessCard();						
					}
					std::wcout << ANSIColors::Cyan << L"Card is present in reader: " << m_readerName << ". Please remove to continue." << ANSIColors::Reset << std::endl;
				}
				else if (!(readerState.dwEventState & SCARD_STATE_PRESENT) && cardPresent)
				{
					//The card was removed
					cardPresent = false;
					std::wcout << ANSIColors::Yellow << L"Card removed from reader: " << m_readerName << ". Insert card to continue." << ANSIColors::Reset << std::endl;
				}
			}
		}
	}

	void Join()
	{
		if (m_thread.joinable())
		{
			m_thread.join();
		}
	}
};


BOOL WINAPI ConsoleHandler(DWORD signal)
{
	switch (signal)
	{
		case CTRL_C_EVENT:
		case CTRL_BREAK_EVENT:
		case CTRL_CLOSE_EVENT:
		case CTRL_SHUTDOWN_EVENT:
			std::wcout << L"Ctrl+C detected. Exiting..." << std::endl;
			ExitProcess(0);
			break;
	}
	
	return TRUE;
}


int wmain(int argc, wchar_t* argv[])
{
	SCARDCONTEXT hContext = { 0 };
	std::vector<std::wstring> readerNameList;
    InitConsole();

	if (!SetConsoleCtrlHandler(ConsoleHandler, TRUE))
	{
		std::wcout << ANSIColors::Red << L"Error: Could not set control handler." << ANSIColors::Reset << std::endl;
		return 1;
	}

	LONG result = SCardEstablishContext(SCARD_SCOPE_USER, NULL, NULL, &hContext);
	if (result == SCARD_E_NO_SERVICE)
	{
		std::wcout << ANSIColors::Red << L"Error: Smart Card service is not running." << ANSIColors::Reset << std::endl;
		return 1;
	}
	else if (result != SCARD_S_SUCCESS)
	{
		std::wcout << ANSIColors::Red << L"Error: Failed to establish context. Error code: " << result << ANSIColors::Reset << std::endl;
		return 1;
	}
	LPWSTR readerList = NULL;
	DWORD length = SCARD_AUTOALLOCATE;
	result = SCardListReadersW(hContext, nullptr, reinterpret_cast<LPWSTR>(&readerList), &length);
	if (SCARD_S_SUCCESS != result)
	{
		std::wcout << ANSIColors::Red << L"Error: Failed to list reader groups. Error code: " << result << ANSIColors::Reset << std::endl;
		SCardReleaseContext(hContext);
		return 1;
	}

	for(const wchar_t* name = readerList; *name != L'\0'; name += wcslen(name)+1)
	{
		readerNameList.push_back(name);
	}
	if (readerNameList.empty())
	{
		std::wcout << ANSIColors::Red << L"No smart card readers found." << ANSIColors::Reset << std::endl;
		SCardFreeMemory(hContext, readerList);
		SCardReleaseContext(hContext);
		return 1;
	}
	//We have at least one reader, let's print them
	std::wcout << ANSIColors::Cyan << L"Available Smart Card Readers:" << ANSIColors::Reset	 << std::endl;
	for (const std::wstring& readerName : readerNameList)
	{
		std::wcout << L" - " << readerName << std::endl;
	}

	std::vector<ReaderWorker> readerWorkerList;

	for (const std::wstring& readerName : readerNameList)
	{
		readerWorkerList.emplace_back(readerName);
		readerWorkerList.back().Start();
	}

	std::cout << "Press Enter to exit..." << std::endl; 
	std::cin.get();

	for (ReaderWorker& w : readerWorkerList)
	{
		w.Stop();
	}

	return 0;
}
