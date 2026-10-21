using _3S.CoDeSys.ImagePool;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass;

internal sealed class ImagePoolItemDescription : IImagePoolItemDescription
{
	private IImagePoolItem _item;

	private string _stImageID;

	private string _stFileName;

	private IAlarmClassObject _referencingAlarmClass;

	public string ImageID => _stImageID;

	public string FileName => _stFileName;

	public IImagePoolItem Item => _item;

	public IAlarmClassObject ReferencingAlarmClass => _referencingAlarmClass;

	internal ImagePoolItemDescription(IImagePoolItem item, string stImageID, string stFileName, IAlarmClassObject referencingAlarmClass)
	{
		_item = item;
		_stImageID = stImageID;
		_referencingAlarmClass = referencingAlarmClass;
		string[] array = stFileName.Split('|');
		if (array != null && 2 == array.Length)
		{
			array = array[1].Split('\\');
			_stFileName = array[array.Length - 1];
		}
		else
		{
			_stFileName = stFileName;
		}
	}
}
