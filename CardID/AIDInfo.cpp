

#include "AIDInfo.h"


std::vector<std::shared_ptr<AIDInfo>> AIDInfo::m_aidList;


AIDInfo::AIDInfo()
{
	m_description = L"";
	m_vendor = L"";
	m_aid = L"";
	m_country = L"";
	m_name = L"";
	m_type = L"";
}

AIDInfo::AIDInfo(std::wstring aid, std::wstring vendor, std::wstring country, std::wstring name, std::wstring description, std::wstring type) : AIDInfo()
{
	this->m_aid = aid;
	this->m_vendor = vendor;
	this->m_country = country;
	this->m_name = name;
	this->m_description = description;
	this->m_type = type;
}

AIDInfo::AIDInfo(std::string aid, std::string vendor, std::string country, std::string name, std::string description, std::string type) : AIDInfo()
{
	this->m_aid = std::wstring(aid.begin(), aid.end());
	this->m_vendor = std::wstring(vendor.begin(), vendor.end());
	this->m_country = std::wstring(country.begin(), country.end());
	this->m_name = std::wstring(name.begin(), name.end());
	this->m_description = std::wstring(description.begin(), description.end());
	this->m_type = std::wstring(type.begin(), type.end());
}



std::vector<byte> AIDInfo::getAIDBytes() const
{
	std::vector<byte> aidBytes;
	size_t len = m_aid.length();
	if (len % 2 != 0)
	{
		throw std::exception("AID length must be even");
	}
	for (size_t i = 0; i < len; i += 2)
	{
		std::wstring byteStr = m_aid.substr(i, 2);
		byte byteVal = (byte)std::stoi(byteStr, nullptr, 16);
		aidBytes.push_back(byteVal);
	}
	return aidBytes;
}


std::wstring AIDInfo::getName() const
{
	return m_name;
}

std::wstring AIDInfo::getDescription() const
{
	return this->m_description;
}


std::wstring AIDInfo::getVendor() const
{
	return this->m_vendor;

}

std::wstring AIDInfo::getCountry() const
{
	return this->m_country;

}


const std::vector<std::shared_ptr<AIDInfo>>& AIDInfo::getAIDList()
{
	if (m_aidList.size() == 0)
	{
		size_t resourceSize;
		void* resourceData;
		HRSRC  hRes = FindResource(NULL, MAKEINTRESOURCE(IDR_AIDLIST), L"TEXT");
		if (hRes == NULL)
		{
			throw std::runtime_error("Failed to find resource");
		}
		HGLOBAL hData = LoadResource(NULL, hRes);
		resourceSize = SizeofResource(NULL, hRes);
		resourceData = LockResource(hData);
		std::string resourceString((char*)resourceData, resourceSize);

		nlohmann::json j = nlohmann::json::parse(resourceString);
		auto array = j[0];
		auto sz = j.size();
		for (auto it = j.begin(); it != j.end(); ++it)
		{
			auto v = it.value();
			std::string aid = v.value("aid", "");
			std::string vendor = v.value("vendor", "");
			std::string country = v.value("country", "");
			std::string name = v.value("name", "");
			std::string description = v.value("description", "");
			std::string type = v.value("type", "");


			std::shared_ptr<AIDInfo> aidInfo = std::make_shared<AIDInfo>(
				aid,
				vendor,
				country,
				name,
				description,
				type
			);

			m_aidList.push_back(aidInfo);

		}
	}
	return m_aidList;
}


std::map<DWORD, std::wstring> ApduErrorNameMap = {
	{ 0x9000, L"Success" },
	{ 0x6200, L"Warning: State of non-volatile memory unchanged" },
	{ 0x6281, L"Warning: Part of returned data may be corrupted" },
	{ 0x6282, L"Warning: End of file reached before reading Le bytes" },
	{ 0x6283, L"Warning: Selected file invalidated" },
	{ 0x6284, L"Warning: File control information not formatted correctly" },
	{ 0x6285, L"Warning: Selected file in termination state" },
	{ 0x62F1, L"Warning: More data available" },
	{ 0x62F2, L"Warning: More data available and proactive command pending" },
	{ 0x6400, L"Execution error" },
	{ 0x6580, L"Generic Processing Error" },
	{ 0x6581, L"Memory failure" },
	{ 0x6700, L"Wrong length" },
	{ 0x6800, L"Class error" },
	{ 0x6881, L"Logical channel not supported" },
	{ 0x6882, L"Secure messaging not supported" },
	{ 0x6981, L"Command incompatible with file structure" },
	{ 0x6982, L"Security status not satisfied" },
	{ 0x6983, L"Authentication method blocked" },
	{ 0x6984, L"Referenced data invalidated" },
	{ 0x6985, L"Conditions of use not satisfied" },
	{ 0x6986, L"Command not allowed (no current EF)" },
	{ 0x6987, L"Expected secure messaging data objects missing" },
	{ 0x6988, L"Secure messaging data objects incorrect" },
	{ 0x6A80, L"Incorrect parameters in the data field" },
	{ 0x6A81, L"Function not supported" },
	{ 0x6A82, L"File not found" },
	{ 0x6A83, L"Record not found" },
	{ 0x6A84, L"Not enough memory space in the file" },
	{ 0x6A85, L"Lc inconsistent with TLV structure" },
	{ 0x6A86, L"Incorrect parameters P1-P2" },
	{ 0x6A87, L"Lc inconsistent with P1-P2" },
	{ 0x6A88, L"Referenced data not found" },
	{ 0x6A89, L"File already exists" },
	{ 0x6A8A, L"DF name already exists" },
	{ 0x6A8B, L"Insufficient space to create EF" },
	{ 0x6A8C, L"File or application not found" },
	{ 0x6A8D, L"Duplicate name" },
	{ 0x6A8E, L"EF or component not found" },
	{ 0x6A8F, L"Record not found" },
	{ 0x6A90, L"Not found" },
	{ 0x6A91, L"Object not found" },
	{ 0x6A92, L"DF name invalid" },
	{ 0x6A93, L"EF or component invalid" },
	{ 0x6A94, L"Invalid parameter in command data field" },
	{ 0x6A95, L"Function not allowed" },
	{ 0x6A96, L"File invalid" },
	{ 0x6A97, L"Data invalid" },
	{ 0x6A98, L"Conditions of use not satisfied" },
	{ 0x6A99, L"Command not allowed" },
	{ 0x6A9A, L"Expected secure messaging data objects missing" },
	{ 0x6A9B, L"Secure messaging data objects incorrect" },
	{ 0x6A9C, L"Secure messaging data objects incorrect" },
	{ 0x6A9D, L"Secure messaging data objects incorrect" },
	{ 0x6A9E, L"Secure messaging data objects incorrect" },
	{ 0x6A9F, L"Secure messaging data objects incorrect" },
	{ 0x6B00, L"Wrong parameter(s) P1-P2" },
	{ 0x6D00, L"Instruction code not supported or invalid" },
	{ 0x6E00, L"Class not supported" },
	{ 0x6F00, L"Technical problem with no diagnostic given" },
};