using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{CDD02D54-BE65-422d-9C4D-1389345678DD}")]
[StorageVersion("3.3.0.0")]
public abstract class SFCContainer : SFCElement, ISFCContainer, ISFCElement, ISFCItem, IGenericObject, IArchivable, ICloneable, IComparable, ISFCAttributeContainer
{
	[DefaultSerialization("ElementList")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected SFCElementList _elementList = new SFCElementList();

	public override long Id
	{
		get
		{
			return base.Id;
		}
		set
		{
			foreach (SFCItem element in _elementList)
			{
				element.IdParent = value;
			}
			base.Id = value;
		}
	}

	public int Count => _elementList.Count;

	private void AttachEvents()
	{
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Expected O, but got Unknown
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Expected O, but got Unknown
		_elementList.ElementAdded += new SFCElementEventHandler(HandleElementAdded);
		_elementList.ElementRemoved += new SFCElementEventHandler(HandleElementRemoved);
	}

	public SFCContainer()
	{
		AttachEvents();
	}

	public override void AfterClone()
	{
		base.AfterClone();
		AttachEvents();
	}

	public override void AfterDeserialize()
	{
		base.AfterDeserialize();
		AttachEvents();
	}

	public void Remove(ISFCElement sfcelem)
	{
		_elementList.Remove(sfcelem);
	}

	public int Find(ISFCElement sfcelem)
	{
		return _elementList.IndexOf(sfcelem);
	}

	public void AttachToElementAdded(SFCElementEventHandler eh)
	{
		_elementList.ElementAdded += eh;
	}

	public void AttachToElementRemoved(SFCElementEventHandler eh)
	{
		_elementList.ElementRemoved += eh;
	}

	public void DetachFromElementAdded(SFCElementEventHandler eh)
	{
		_elementList.ElementAdded -= eh;
	}

	public void DetachFromElementRemoved(SFCElementEventHandler eh)
	{
		_elementList.ElementRemoved -= eh;
	}

	public ISFCElement Get(int idx)
	{
		return _elementList[idx];
	}

	public void Remove(int idx)
	{
		_elementList.RemoveAt(idx);
	}

	protected void Insert(int idx, ISFCElement elem)
	{
		_elementList.Insert(idx, elem);
	}

	protected void Append(ISFCElement elem)
	{
		_elementList.Add(elem);
	}

	private void HandleElementAdded(object sender, SFCElementEventArgs e)
	{
		((e.Element as SFCItem) ?? throw new ArgumentException("e", "e.Element is not an SFCItem")).IdParent = Id;
	}

	private void HandleElementRemoved(object sender, SFCElementEventArgs e)
	{
		SFCItem obj = (e.Element as SFCItem) ?? throw new ArgumentException("e", "e.Element is not an SFCItem");
		obj.IdParent = obj.IDVOID;
	}
}
