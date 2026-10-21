using System;
using _3S.CoDeSys.Core.Online;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmGroup.SyncDownload;

internal sealed class SyncTextList : ISyncOnlineFile
{
	private ISyncOnlineFileProvider _provider;

	private Guid _gdDevice = Guid.Empty;

	private Guid _gdApplication = Guid.Empty;

	private TextListFile _textListFile;

	public ISyncOnlineFileProvider Provider => _provider;

	public string Name => _textListFile.FileName;

	public string RtsFileName => string.Empty;

	public string Description => Strings.DownloadTextlistDescription_SyncFileDescription;

	public string RtsFilePath => "$visu$";

	public string HostFilePath => string.Empty;

	public Guid DeviceObject => _gdDevice;

	public Guid Application => _gdApplication;

	public bool IsDynamicStream => true;

	public SyncOnlineFileTiming Timing => (SyncOnlineFileTiming)1;

	public object Tag => _textListFile;

	internal SyncTextList(ISyncOnlineFileProvider provider, Guid gdDevice, Guid gdApplication, TextListFile textListFile)
	{
		_provider = provider;
		_gdDevice = gdDevice;
		_gdApplication = gdApplication;
		_textListFile = textListFile;
	}
}
