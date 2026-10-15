#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class TopologicalInsertAction : AbstractAction
{
	private ICFCItem _item;

	private int _index = -1;

	private bool _alwaysAssignNewIds;

	public override string Description => string.Empty;

	public TopologicalInsertAction(IHost host, ICFCItem item, bool alwaysAssignNewIds, bool useElementPageId = false)
		: base(host)
	{
		if (host == null)
		{
			throw new ArgumentNullException("host");
		}
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		_item = item;
		_alwaysAssignNewIds = alwaysAssignNewIds;
		_bUseElementPageId = useElementPageId;
		AssignPageId(item);
	}

	public override object Undo()
	{
		GetModifiableImplementationObject().Items.RemoveAt(_index);
		_item.OwningList = null;
		return new long[1] { _item.Id };
	}

	public override object Redo()
	{
		//IL_004d: Unknown result type (might be due to invalid IL or missing references)
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		long num = ((_host.SelectedPageIds == null || _host.SelectedPageIds.Length != 1) ? (-1) : ((!_bUseElementPageId || !(_item is ICFCElement2)) ? _host.SelectedPageIds[0] : ((ICFCElement2)_item).OwningPageId));
		if (_index < 0)
		{
			if (modifiableImplementationObject.Items.Count == 0)
			{
				_index = 0;
			}
			else
			{
				int num2 = -1;
				int num3 = -1;
				int num4 = -1;
				int num5 = -1;
				int index = -1;
				int index2 = -1;
				int index3 = 0;
				for (int i = 0; i < modifiableImplementationObject.Items.Count; i++)
				{
					ICFCItem obj = modifiableImplementationObject.Items[i];
					ICFCElement2 val = (ICFCElement2)(object)((obj is ICFCElement2) ? obj : null);
					if (val == null || val.OwningPageId != num)
					{
						continue;
					}
					int x = ((ICFCItem)val).Bounds.X;
					int num6 = ((ICFCItem)val).Bounds.Y - _item.Bounds.Y;
					if ((num6 > 0 && num6 < num3) || (num6 > 0 && num3 < 0))
					{
						num3 = num6;
						index = i;
					}
					if ((num6 > 0 && num6 < num4) || (num6 > 0 && num4 < 0))
					{
						if (num6 == num4)
						{
							if (x < num5)
							{
								index3 = i;
							}
						}
						else
						{
							index3 = i;
						}
						num4 = num6;
						num5 = x;
					}
					if (num6 == 0)
					{
						num3 = 0;
						int num7 = x - _item.Bounds.X;
						if ((num7 > 0 && num7 < num2) || (num7 > 0 && num2 < 0))
						{
							num2 = num7;
							index2 = i;
						}
					}
				}
				if (num3 > 0)
				{
					if (num4 > 0)
					{
						_index = index3;
					}
					else
					{
						_index = index;
					}
				}
				else if (num3 == 0)
				{
					if (num2 > 0)
					{
						_index = index2;
					}
					else if (num4 > 0)
					{
						_index = index3;
					}
					else
					{
						_index = -1;
					}
				}
				else
				{
					_index = -1;
				}
			}
			if (_index == -1)
			{
				if (num == -1)
				{
					_index = modifiableImplementationObject.Items.Count;
				}
				else
				{
					_index = modifiableImplementationObject.Items.IndexOf(num) + 1;
					while (_index < modifiableImplementationObject.Items.Count && !(modifiableImplementationObject.Items[_index] is ICFCPage))
					{
						_index++;
					}
				}
			}
		}
		Debug.Assert(_index >= 0);
		ICFCItem val2 = AbstractAction.CreateCloneOfPrototypeItem<ICFCItem>(_item, modifiableImplementationObject, _alwaysAssignNewIds);
		modifiableImplementationObject.Items.Insert(_index, val2);
		_alwaysAssignNewIds = false;
		return new long[1] { _item.Id };
	}
}
