#import "typedef.i"
#{
#include "utility.h"
#}

namespace pafstd
{
	struct #PAFSTD_EXPORT File
	{
		typedef uint64_t Handle;
		enum class OpenMode
		{
			read_only,
			write_truncate,
			read_write
		};

		enum class SeekMode
		{
			begin,
			end,
			current,
		};
		static bool IsValidHandle(Handle handle);
		static Handle Open(string_t utf8Path, OpenMode mode);
		static (bool success, size_t bytesRead) Read(Handle handle, byte_t* buffer, size_t size);
		static (bool success, size_t bytesWritten) Write(Handle handle, #const byte_t* buffer, size_t size);
		static (bool success) Seek(Handle handle, int64_t offset, SeekMode mode);
		static (bool success, uint64_t position) Tell(Handle handle);
		static (bool success, uint64_t size) Size(Handle handle);
		static (bool success) Close(Handle handle);
	};
}

