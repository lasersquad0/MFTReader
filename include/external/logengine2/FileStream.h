/*
 * FileStream.h
 *
 * Copyright 2026, LogEngine2 Project. All rights reserved.
 *
 * See the COPYING file for the terms of usage and distribution.
 */

#ifndef FILESTREAM_H
#define FILESTREAM_H

//#include <string.h> // for strlen() under Linux
#ifdef WIN32
#include <share.h>
#endif

#include <string.h>
#include <string>
#include <exception>
#include <locale>
#include "Common.h"

LOGENGINE_NS_BEGIN

enum TFileMode: int { fmRead, fmWrite, fmReadWrite, fmWriteTrunc };
enum TSharingMode: int { shDefault, shDenyNo, shDenyRead, shDenyWrite, shDenyReadWrite };
enum class TSeekMode { smFromBegin, smFromEnd, smFromCurrent };

#ifdef WIN32

 // this is my special sharing mode
#define _SH_DEFAULT 0

//TSharingMode is array index here
static const int SharingModes[] { _SH_DEFAULT, _SH_DENYNO, _SH_DENYRD, _SH_DENYWR, _SH_DENYRW };

//TFileMode is array index here
static const int DefaultSharingModes[] { _SH_DENYNO, _SH_DENYWR, _SH_DENYWR, _SH_DENYWR };

#endif

#define IO_EXCEPTION_PREFIX "IOException : "

class IOException : public std::exception
{
public:
	IOException(const char* Message) { Text = Message; whatText = IO_EXCEPTION_PREFIX + std::string(Message); }
	IOException(const std::string& Message) { Text = Message; whatText = IO_EXCEPTION_PREFIX + Message; }
	IOException(const IOException& ex) { Text = ex.Text; whatText = ex.whatText; }
	~IOException() noexcept override {}
	IOException& operator=(const IOException& ex) { Text = ex.Text; whatText = ex.whatText;	return *this; }
	const char* what() const noexcept override { return whatText.c_str(); }
	//std::string GetError(void);
private:
	std::string Text;
	std::string whatText;
};

class TStream;
using TStreamManip = TStream& (*)(TStream&);

class TStream
{
protected:
	bool FEOF = false;
public:
	virtual ~TStream() {}
	virtual int Read(void* Buffer, size_t Size) = 0;
	virtual size_t Write(const void* Buffer, const size_t Size) = 0;
	virtual size_t Length() const = 0;
	virtual off_t Seek(const off_t Offset, const TSeekMode sMode) = 0;
	virtual void Flush() const = 0;
	//virtual int ReadChar();
	//virtual int ReadWChar();
	virtual std::string ReadPString();
	virtual void WritePString(const std::string& str);
	virtual bool Eof() { return FEOF; }

	TStream& operator<<(TStreamManip manip)
	{
		return manip(*this);
	}

	template<class R>
	void operator >>(R& Value)
	{
		if constexpr (std::is_integral<R>::value || std::is_floating_point<R>::value)
		{
			if (Read(&Value, sizeof(Value)) != sizeof(Value)) // integral type needs to be read in full, that is why we throw an exception if not.
				throw IOException("End of stream reached!");
		}
		else if constexpr (std::is_pointer<R>::value)
		{
			if (Read(&Value, sizeof(Value)) != sizeof(Value)) // pointer type also needs to be read in full, we throw an exception if not.
				throw IOException("End of stream reached!");
		}
		else if constexpr (std::is_base_of<std::basic_string<typename R::value_type, typename R::traits_type>, R>::value)
		{
			Value = ReadString<R>();
		}
		else 
			static_assert(false, "Type is not supported");
	}

	template<typename W>
	TStream& operator <<(const W& Value)
	{
		if constexpr (std::is_integral<W>::value || std::is_floating_point<W>::value)
		{
			Write(&Value, sizeof(Value));
		}
		else if constexpr (std::is_pointer<W>::value)
		{
			Write(&Value, sizeof(Value));
		}
		else if constexpr (std::is_base_of<std::basic_string<typename W::value_type, typename W::traits_type>, W>::value)
		{
			Write(Value.data(), Value.size() * sizeof(typename W::value_type));
		}
		else
			static_assert(false, "Type is not supported");

		return *this;
	}

	//template<typename CharT/*, typename Traits*/>
	/*TStream& operator<<(std::basic_ostream<CharT>& (*manip)(std::basic_ostream<CharT>&))
	{
		if (manip == std::endl<CharT>) 
		{
			// Your custom logic for endl goes here
			*this << '\n';
			this->Flush();
		}
		else
		{
			throw IOException("Manipulator is not supported!");
		}
		
		return *this;
	}*/

	template<typename R>
	int ReadChar()
	{
		typename R::value_type c;
		if (Read(&c, sizeof(c)) == sizeof(typename R::value_type))
			return c;
		else
			return -1;
	}

	int ReadChar()
	{
		char c;
		if (Read(&c, sizeof(char)) == sizeof(char))
			return c;
		else
			return -1;
	}

	// reading string char-by-char until EndLineChar ('\n') reached.
	// characters sequence may contain \r\n as end of string, then delete \r if it goes before \n 
	template<typename R>
	R ReadString()
	{
		// check if class R is instantiation or descendant of std::basic_string
		static_assert(std::is_base_of<std::basic_string<typename R::value_type, typename R::traits_type>, R>::value);

		R value{};
		do
		{
			int c = ReadChar<R>();
			if (c == EndLineChar)
			{
				if (value.size() > 0 && value[value.size() - 1] == CRChar) value.resize(value.size() - 1); // if '\r' has been read right BEFORE '\n' delete it
				return value;
			};
			if (c == -1) return value; // end of file reached
			value += static_cast<typename R::value_type>(c);
		} while (true);

		return value;
	}


	TStream& operator <<(const char* Value)    { Write(Value, strlen(Value)); return *this; }
	TStream& operator <<(char* Value)          { Write(Value, strlen(Value)); return *this; }
	TStream& operator <<(const wchar_t* Value) { Write(Value, wcslen(Value) * sizeof(wchar_t)); return *this; }
	TStream& operator <<(wchar_t* Value)       { Write(Value, wcslen(Value) * sizeof(wchar_t)); return *this; }

	//void operator <<(const std::string& Value) { Write(Value.data(), Value.length()); Write(EndLine, strlen(EndLine)); } // need Endline to determine where string ends
	//void operator <<(const std::wstring& Value) { Write(Value.data(), Value.length()*sizeof(std::wstring::value_type)); Write(EndLineU, wcslen(EndLineU)*sizeof(std::wstring::value_type)); } // need Endline to determine where string ends
	//void operator >>(std::string& Value);
	//void operator >>(std::wstring& Value);
};

// implementation of manipulator
inline TStream& endl(TStream& stream)
{
	stream << EndLineChar;
    stream.Flush(); // because we write end line char
	return stream;
}

#define DEFAULT_BUF_SIZE 1024

class TMemoryStream : public TStream
{
public:
	using pos_type = size_t;
private:
	uint8_t* FMemory = nullptr;
	pos_type FSize = 0;
	pos_type FRPos = 0;
	pos_type FWPos = 0;
	bool FNeedFree = true;

	void ResetPos();
	//TODO SeekR and SeekW have another return type than Seek(), shall we make them equal?
	off_t Seek(const off_t, const TSeekMode) override { return -1; } // hide Seek, use SeekR and SeekW instead
public:
	TMemoryStream(uint BuffSize = DEFAULT_BUF_SIZE) { FMemory = new uint8_t[BuffSize]; }
	~TMemoryStream() override { if (FNeedFree) free(FMemory); }
	int Read(void* Buffer, size_t Size) override;
	size_t Write(const void* Buffer, const size_t Size) override;
	size_t Length() const override { return FSize; }
	pos_type SeekR(const off_t Offset, const TSeekMode sMode);
	pos_type SeekW(const off_t Offset, const TSeekMode sMode);
	void Flush() const override {}; // do nothing for memory stream
	void SetBuffer(uint8_t* Buffer, size_t Size);
	void UnsetBuffer();
};


class TFileStream: public TStream
{
private:
	std::string FFileName;
	TFileMode FFileMode;
	TSharingMode FSharingMode;
	int hf = 0;  // file handle
public:
	// if Append=true then file will be opened with _O_APPEND flag (Moves the file pointer to the end of the file before every write operation)
	TFileStream(const std::string& FileName, const TFileMode fMode = TFileMode::fmWrite, const TSharingMode sMode = TSharingMode::shDefault, bool Append = false);
	~TFileStream() override;
	int Read(void* Buffer, size_t Size) override;
	size_t Write(const void* Buffer, const size_t Size) override;
	size_t Write(const std::string& str);
	size_t WriteLn(const std::string& str);
	size_t WriteLn(const void* Buffer, const size_t Size);
	size_t WriteCRLF(void);
	size_t Length() const override;
	void Lock();
	void Unlock();
	void Flush() const override;

	/* Moves the current position in the file.
	 * When sMode=smFromEnd the current position moves _back_ (to the beginning).
	 * Negative values of Offset parameter are allowed only when sMode=smFromCurrent.
	 */
	off_t Seek(const off_t Offset, const TSeekMode sMode) override;

	std::string GetFileName() const { return FFileName; }

};

// helper class to safe unlock file if an excpetion thrown between Lock and Unlock calls.
// works very similar to std::lock_guard for mutexes
class FileLockerGuard
{
	TFileStream& FF;
public:
	FileLockerGuard(TFileStream& f) :FF(f) { f.Lock(); }
	~FileLockerGuard() { FF.Unlock(); }
};

LOGENGINE_NS_END

#ifdef LOGENGINE_HEADER_ONLY
#include "FileStream-hdr.h"
#endif

#endif //FILESTREAM_H
