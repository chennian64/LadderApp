using System.IO;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmGroup.SyncDownload;

internal sealed class TextListFile
{
	private Stream _stream;

	private string _stFileName;

	internal Stream FileContent => _stream;

	internal string FileName => _stFileName;

	internal TextListFile(Stream stream, string stFilename)
	{
		_stream = stream;
		_stFileName = stFilename;
	}
}
