#pragma once
#include <Windows.h>
#include <vector>
#include <optional>
#include <map>
#include <string>

extern std::map<DWORD, std::wstring> ApduErrorNameMap;


class APDU
{
public:
	APDU(byte cla, byte ins, byte p1, byte p2, std::vector<uint8_t> d, byte le = 0, bool hasLe = false);
	void setData(std::vector<uint8_t> data);
	const std::vector<uint8_t> getData();
	const std::vector<uint8_t> serialize();

	void setLE(uint8_t le) { this->has_le = true; this->length_expected = le; }
	static APDU SelectApplication(std::vector<uint8_t> AID);

private:
	byte m_class;
	byte m_instruction;
	byte m_p1;
	byte m_p2;
	std::optional<uint8_t> length_expected;
	bool has_le;
	std::vector<uint8_t> data;
};