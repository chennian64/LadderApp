using System;
using _3S.CoDeSys.Core.Online;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmConfiguration.SyncDownload;

internal sealed class SyncAlarmConfigurationDescriptionFile : ISyncOnlineFile
{
	private ISyncOnlineFileProvider _provider;

	private Guid _gdDevice = Guid.Empty;

	private Guid _gdApplication = Guid.Empty;

	private AlarmConfigurationDescriptionFile _alarmConfigurationDescriptionFile;

	public ISyncOnlineFileProvider Provider => _provider;

	public string Name => _alarmConfigurationDescriptionFile.FileName;

	public string RtsFileName => string.Empty;

	public string Description => Strings.DownloadAlarmConfigurationDescription_SyncFileDescription;

	public string RtsFilePath => "$alarms$";

	public string HostFilePath => string.Empty;

	public Guid DeviceObject => _gdDevice;

	public Guid Application => _gdApplication;

	public bool IsDynamicStream => true;

	public SyncOnlineFileTiming Timing => (SyncOnlineFileTiming)1;

	public object Tag => _alarmConfigurationDescriptionFile;

	internal SyncAlarmConfigurationDescriptionFile(ISyncOnlineFileProvider provider, Guid gdDevice, Guid gdApplication, AlarmConfigurationDescriptionFile alarmConfigurationDescriptionFile)
	{
		_provider = provider;
		_gdDevice = gdDevice;
		_gdApplication = gdApplication;
		_alarmConfigurationDescriptionFile = alarmConfigurationDescriptionFile;
	}
}
