using System.Collections.Generic;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImagePool;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass;

internal sealed class ReferencedImagePool : IReferencedImagePool
{
	private IImagePoolObject _imagePool;

	private List<IImagePoolItemDescription> _lstItems;

	public string ImagePoolName => ((IObject)_imagePool).MetaObject.Name;

	public IImagePoolObject ImagePool => _imagePool;

	public ICollection<IImagePoolItemDescription> ImagePoolItems => _lstItems;

	internal ReferencedImagePool(IImagePoolObject imagePool)
	{
		_imagePool = imagePool;
		_lstItems = new List<IImagePoolItemDescription>();
	}

	public bool ContainsImage(string stImageId)
	{
		bool flag = false;
		int num = 0;
		while (!flag && num < _lstItems.Count)
		{
			flag = stImageId.Equals(_lstItems[num].ImageID);
			if (!flag)
			{
				num++;
			}
		}
		return flag;
	}

	public void Add(IImagePoolItem item, IAlarmClassObject referencingAlarmClass)
	{
		_lstItems.Add((IImagePoolItemDescription)(object)new ImagePoolItemDescription(item, item.ID, item.FileID, referencingAlarmClass));
	}

	public void AddItemsIfNotExisting(IReferencedImagePool other)
	{
		foreach (ImagePoolItemDescription imagePoolItem in other.ImagePoolItems)
		{
			if (!ContainsImage(imagePoolItem.ImageID))
			{
				_lstItems.Add((IImagePoolItemDescription)(object)new ImagePoolItemDescription(imagePoolItem.Item, imagePoolItem.ImageID, imagePoolItem.FileName, imagePoolItem.ReferencingAlarmClass));
			}
		}
	}
}
