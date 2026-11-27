#include "APDU.h"


APDU APDU::SelectApplication(std::vector<uint8_t> AID)
{
	return APDU(0x00, 0xA4, 0x04, 0x00, AID, 0x00, true);
}


APDU::APDU(byte cla, byte ins, byte p1, byte p2, std::vector<uint8_t> d, byte le, bool hasLe)
{
	m_class = cla;
	m_instruction = ins;
	m_p1 = p1;
	m_p2 = p2;	
	data = d;
	length_expected = le;
	if (le || hasLe)
	{
		has_le = true;
	}
}

void APDU::setData(std::vector<uint8_t> d)
{
	data = d;
}


const std::vector<uint8_t> APDU::getData()
{
	return data;
}

const std::vector<uint8_t> APDU::serialize()
{
	std::vector<uint8_t> serialized;
	serialized.push_back(m_class);
	serialized.push_back(m_instruction);
	serialized.push_back(m_p1);
	serialized.push_back(m_p2);
	if (data.size() > 0) 
	{
		serialized.push_back(static_cast<uint8_t>(data.size())); //LC
		serialized.insert(serialized.end(), data.begin(), data.end());
	}
	if (length_expected.has_value())
	{
		serialized.push_back(length_expected.value());
	}
	return serialized;
}