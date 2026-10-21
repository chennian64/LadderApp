using System.IO;
using _3S.CoDeSys.Core.External;
using _3S.CoDeSys.ImagePool;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass.SyncDownload;

internal sealed class ImageFile
{
	private IFileReference _fr;

	private string _stFileName;

	private IAlarmClassObject _referencingAlarmClass;

	private string _stImageID;

	internal Stream FileContent
	{
		get
		{
			Stream result = null;
			if (_fr != null)
			{
				byte[] physicalData = _fr.GetPhysicalData();
				if (physicalData != null)
				{
					result = new MemoryStream(physicalData);
				}
			}
			return result;
		}
	}

	internal string FileName => _stFileName;

	internal IAlarmClassObject ReferencingAlarmClass => _referencingAlarmClass;

	internal string ImageID => _stImageID;

	internal ImageFile(IFileReference fr, IImagePoolItem item, IAlarmClassObject referencingAlarmClass)
	{
		_fr = fr;
		_referencingAlarmClass = referencingAlarmClass;
		string fileID = item.FileID;
		_stImageID = item.ID;
		string[] array = fileID.Split('|');
		if (array != null && 2 == array.Length)
		{
			array = array[1].Split('\\');
			_stFileName = array[array.Length - 1];
		}
		else
		{
			_stFileName = fileID;
		}
	}
}
