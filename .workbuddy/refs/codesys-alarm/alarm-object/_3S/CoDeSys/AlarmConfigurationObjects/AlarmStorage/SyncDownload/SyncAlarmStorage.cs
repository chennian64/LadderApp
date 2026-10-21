using System;
using _3S.CoDeSys.AlarmConfigurationObjects.Download;
using _3S.CoDeSys.Core.Online;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmStorage.SyncDownload;

internal sealed class SyncAlarmStorage : ISyncOnlineFile2, ISyncOnlineFile
{
	private ISyncOnlineFileProvider _provider;

	private Guid _gdDevice = Guid.Empty;

	private Guid _gdApplication = Guid.Empty;

	private Version _version;

	private string _stSubdirectory;

	private IAlarmStorageDownload _download;

	private bool _bAlreadyUpToDate;

	public ISyncOnlineFileProvider Provider => _provider;

	public string Name => _download.AlarmStorageFileName;

	public string RtsFileName => string.Empty;

	public string Description => Strings.DownloadAlarmStorage_SyncFileDescription;

	public string RtsFilePath => $"$alarms$/{_stSubdirectory}";

	public string HostFilePath => string.Empty;

	public Guid DeviceObject => _gdDevice;

	public Guid Application => _gdApplication;

	public bool IsDynamicStream => true;

	public SyncOnlineFileTiming Timing => (SyncOnlineFileTiming)1;

	public object Tag => _download;

	public bool UseLegacyHostPath => _version < DownloadTransferHelper.RTS_VERSION_3580;

	public string LegacyHostPath
	{
		get
		{
			if (_version >= DownloadTransferHelper.RTS_VERSION_3580)
			{
				return string.Empty;
			}
			return _download.AlarmStorageFileName;
		}
	}

	public bool AlreadyUpToDate
	{
		get
		{
			return _bAlreadyUpToDate;
		}
		set
		{
			_bAlreadyUpToDate = value;
		}
	}

	internal SyncAlarmStorage(ISyncOnlineFileProvider provider, Guid gdDevice, Guid gdApplication, Version version, string stSubdirectory, IAlarmStorageDownload download)
	{
		_provider = provider;
		_gdDevice = gdDevice;
		_gdApplication = gdApplication;
		_version = version;
		_stSubdirectory = stSubdirectory;
		_download = download;
	}
}
