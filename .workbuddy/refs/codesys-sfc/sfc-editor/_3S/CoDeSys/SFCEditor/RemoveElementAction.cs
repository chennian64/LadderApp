using System;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class RemoveElementAction : AbstractAction
{
	private ISFCElement _oldelement;

	private int _nPos = -1;

	public override string Description => string.Empty;

	public RemoveElementAction(SFCEditor editor, long idItem, bool bSelection)
		: base(editor, bSelection)
	{
		ISFCElement element = GetElement(idItem, bWriteAccess: false);
		if (element != null)
		{
			ref ISFCElement oldelement = ref _oldelement;
			object obj = ((ICloneable)element).Clone();
			oldelement = (ISFCElement)((obj is ISFCElement) ? obj : null);
			ISFCElement element2 = GetElement(((ISFCItem)element).IdParent, bWriteAccess: false);
			ISFCContainer val = (ISFCContainer)(object)((element2 is ISFCContainer) ? element2 : null);
			if (val != null)
			{
				_nPos = val.Find(element);
			}
		}
		_id = idItem;
	}

	public override LList<long> Undo(bool bUpdate)
	{
		LList<long> lList = new LList<long>();
		if (_nPos >= 0 && _oldelement != null && _editor.GetImplementationObject(bToModify: true) != null)
		{
			ISFCElement element = GetElement(((ISFCItem)_oldelement).IdParent, bWriteAccess: true);
			ISFCContainer val = (ISFCContainer)(object)((element is ISFCContainer) ? element : null);
			if (val != null)
			{
				object obj = ((ICloneable)_oldelement).Clone();
				ISFCElement val2 = (ISFCElement)((obj is ISFCElement) ? obj : null);
				if (val is ISFCBranch && _oldelement is ISFCSegment)
				{
					((ISFCBranch)((val is ISFCBranch) ? val : null)).InsertSegment(_nPos, (ISFCSegment)(object)((val2 is ISFCSegment) ? val2 : null));
				}
				else if (val is ISFCSegment && _oldelement is ISFCSegmentElement)
				{
					((ISFCSegment)((val is ISFCSegment) ? val : null)).InsertElement(_nPos, (ISFCSegmentElement)(object)((val2 is ISFCSegmentElement) ? val2 : null));
				}
				else
				{
					if (!(val is ISFCStep) || !(_oldelement is ISFCActionAssociation))
					{
						throw new InvalidOperationException("Undoaction does contain invalid information");
					}
					((ISFCStep)((val is ISFCStep) ? val : null)).InsertActionAssociation(_nPos, (ISFCActionAssociation)(object)((val2 is ISFCActionAssociation) ? val2 : null));
				}
				try
				{
					_editor.BeginUpdate();
					_editor.UpdateCells(val2, bRemove: false, bReset: false);
					if (bUpdate)
					{
						_editor.LayoutCells();
					}
				}
				finally
				{
					_editor.EndUpdate();
				}
				if (_bSelection)
				{
					SFCIdCollector sFCIdCollector = new SFCIdCollector(bElementsOnly: true, bWithAttributes: false);
					_oldelement.Accept((ISFCElementVisitor)(object)sFCIdCollector);
					lList.AddRange(sFCIdCollector.Ids);
				}
			}
		}
		return lList;
	}

	public override LList<long> Redo(bool bUpdate)
	{
		LList<long> lList = new LList<long>();
		if (_nPos >= 0 && _oldelement != null)
		{
			ISFCImplementationObject implementationObject = _editor.GetImplementationObject(bToModify: true);
			if (implementationObject != null)
			{
				ISFCElement element = GetElement(((ISFCItem)_oldelement).IdParent, bWriteAccess: true);
				ISFCContainer val = (ISFCContainer)(object)((element is ISFCContainer) ? element : null);
				if (val != null)
				{
					val.Remove(_nPos);
					if (_bSelection)
					{
						ISFCElement val2 = (ISFCElement)(object)val;
						int num = _nPos;
						if (num >= val.Count)
						{
							num--;
						}
						if (num >= 0)
						{
							val2 = val.Get(num);
						}
						else if (val is ISFCSegment && ((ISFCItem)val).IdParent != ((ISFCItem)val).IDVOID)
						{
							val2 = implementationObject.GetElement(((ISFCItem)val).IdParent);
							if (val2 is ISFCMacro)
							{
								val2 = (ISFCElement)(object)val;
							}
						}
						if (val2 != null)
						{
							lList.Add(((ISFCItem)val2).Id);
						}
					}
					try
					{
						_editor.BeginUpdate();
						_editor.UpdateCells(_oldelement, bRemove: true, bReset: false);
						if (bUpdate)
						{
							_editor.LayoutCells();
						}
					}
					finally
					{
						_editor.EndUpdate();
					}
				}
			}
		}
		return lList;
	}
}
