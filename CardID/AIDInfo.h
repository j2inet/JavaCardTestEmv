#pragma once

#include <vector>
#include <string>
#include <memory>
#include <Windows.h>
#include <exception>
#include "resource.h"
#include "json.h"

class AIDInfo {
public:
	AIDInfo();
	AIDInfo(std::wstring aid, std::wstring vendor, std::wstring country, std::wstring name, std::wstring description, std::wstring type);
	AIDInfo(std::string aid, std::string vendor, std::string country, std::string name, std::string description, std::string type);
	std::vector<byte> getAIDBytes() const;
	static const std::vector<std::shared_ptr<AIDInfo>>& getAIDList();

	std::wstring getName() const;
	std::wstring getDescription() const;
	std::wstring getVendor() const;
	std::wstring getCountry()	const;
private:
	std::wstring  m_aid;
	std::wstring m_vendor;
	std::wstring m_country;
	std::wstring m_name;
	std::wstring m_description;
	std::wstring m_type;

	static std::vector<std::shared_ptr<AIDInfo>> m_aidList;
};