using System;
using System.Diagnostics;
using System.IO;
using System.Windows.Forms;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects.Download;

[DebuggerDisplay("UpdateDownload: {_stLocalFilePath} -> {_stAlarmStorageFileName}")]
internal class UpdateDownload : IAlarmStorageDownload
{
	protected string _stLocalFilePath;

	protected string _stAlarmStorageFileName;

	private string _stSubdirectory;

	public string AlarmStorageFileName => _stAlarmStorageFileName;

	internal UpdateDownload(string stLocalFilePath, string stAlarmStorageFileName, string stSubdirectory)
	{
		_stLocalFilePath = stLocalFilePath;
		_stAlarmStorageFileName = stAlarmStorageFileName;
		_stSubdirectory = stSubdirectory;
	}

	public virtual void Perform(IOnlineDevice3 onlineDevice, IProgressCallback cb)
	{
		//IL_0071: Unknown result type (might be due to invalid IL or missing references)
		//IL_0097: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ad: Expected I4, but got Unknown
		AuthFileStream authFileStream = null;
		IFileDownload2 val = null;
		IAsyncResult asyncResult = null;
		try
		{
			authFileStream = AuthFile.Open(_stLocalFilePath, FileMode.Open);
			long num = 0L;
			long num2 = -1L;
			long num3 = 0L;
			string arg = string.Empty;
			if (!string.IsNullOrEmpty(_stSubdirectory))
			{
				arg = $"{_stSubdirectory}/";
			}
			string text = $"{arg}{_stAlarmStorageFileName}";
			IFileDownload obj = ((IOnlineDevice2)onlineDevice).CreateFileDownload((Stream)authFileStream, text);
			val = (IFileDownload2)(object)((obj is IFileDownload2) ? obj : null);
			if (val is ICheckedFileTransfer)
			{
				((ICheckedFileTransfer)val).DisableCheckedFileTransfer();
			}
			asyncResult = ((IFileDownload)val).BeginDownload(true, (AsyncCallback)null, (object)null);
			DownloadProgress val2 = default(DownloadProgress);
			while (!asyncResult.AsyncWaitHandle.WaitOne(10, exitContext: false))
			{
				val.GetProgress(asyncResult, ref val2, ref num, ref num2);
				switch ((int)val2)
				{
				case 0:
					if (cb != null)
					{
						cb.TaskProgress(Strings.ReadingFileInfo, 0);
					}
					break;
				case 1:
					if (cb != null)
					{
						cb.TaskProgress(string.Format(Strings.DownloadAlarmStorageInitialize, _stAlarmStorageFileName), 0);
					}
					break;
				case 2:
					if (cb != null)
					{
						cb.TaskProgress(string.Format(Strings.DownloadAlarmStorageDownload, _stAlarmStorageFileName), (int)(num - num3));
					}
					num3 = num;
					break;
				case 3:
					if (cb != null)
					{
						cb.TaskProgress(string.Format(Strings.DownloadAlarmStorageFinish, _stAlarmStorageFileName), 0);
					}
					break;
				}
				Application.DoEvents();
			}
		}
		catch (Exception ex)
		{
			APEnvironment.MessageService.Error(ex.Message, string.Empty, (object[])null);
		}
		finally
		{
			authFileStream?.Close();
		}
		if (val != null && asyncResult != null)
		{
			((IFileDownload)val).EndDownload(asyncResult);
		}
		AuthFile.Delete(_stLocalFilePath);
	}

	public virtual FileStream GetFileStream()
	{
		return new AuthFileStream(_stLocalFilePath, FileMode.Open);
	}
}
