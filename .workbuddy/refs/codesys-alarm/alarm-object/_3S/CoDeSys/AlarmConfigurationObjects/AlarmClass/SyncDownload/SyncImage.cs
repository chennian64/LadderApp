using System;
using _3S.CoDeSys.Core.Online;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass.SyncDownload;

internal sealed class SyncImage : ISyncOnlineFile
{
	private ISyncOnlineFileProvider _provider;

	private Guid _gdDevice = Guid.Empty;

	private Guid _gdApplication = Guid.Empty;

	private ImageFile _imageFile;

	public ISyncOnlineFileProvider Provider => _provider;

	public string Name => _imageFile.FileName;

	public string RtsFileName => string.Empty;

	public string Description => Strings.DownloadImage_SyncFileDescription;

	public string RtsFilePath => "$visu$";

	public string HostFilePath => string.Empty;

	public Guid DeviceObject => _gdDevice;

	public Guid Application => _gdApplication;

	public bool IsDynamicStream => true;

	public SyncOnlineFileTiming Timing => (SyncOnlineFileTiming)1;

	public object Tag => _imageFile;

	internal SyncImage(ISyncOnlineFileProvider provider, Guid gdDevice, Guid gdApplication, ImageFile imageFile)
	{
		_provider = provider;
		_gdDevice = gdDevice;
		_gdApplication = gdApplication;
		_imageFile = imageFile;
	}
}
