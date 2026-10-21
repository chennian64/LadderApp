using System.IO;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Online;

namespace _3S.CoDeSys.AlarmConfigurationObjects.Download;

internal interface IAlarmStorageDownload
{
	string AlarmStorageFileName { get; }

	void Perform(IOnlineDevice3 onlineDevice, IProgressCallback cb);

	FileStream GetFileStream();
}
