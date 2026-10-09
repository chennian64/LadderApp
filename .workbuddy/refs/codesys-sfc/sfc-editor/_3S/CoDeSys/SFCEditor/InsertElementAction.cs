using System;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class InsertElementAction : AbstractAction
{
	private ISFCElement _element;

	private long _idParent;

	private int _nPos = -1;

	public override string Description => string.Empty;

	public InsertElementAction(SFCEditor editor, long idParent, int nPos, ISFCElement element, bool bSelection)
		: base(editor, bSelection)
	{
		if (element != null)
		{
			_idParent = idParent;
			ref ISFCElement element2 = ref _element;
			object obj = ((ICloneable)element).Clone();
			element2 = (ISFCElement)((obj is ISFCElement) ? obj : null);
			if (_element != null && GetElement(_idParent, bWriteAccess: false) is ISFCContainer)
			{
				_nPos = nPos;
			}
		}
	}

	public override LList<long> Undo(bool bUpdate)
	{
		LList<long> lList = new LList<long>();
		if (_nPos >= 0 && _element != null)
		{
			ISFCImplementationObject implementationObject = _editor.GetImplementationObject(bToModify: true);
			if (implementationObject != null)
			{
				ISFCElement element = GetElement(_idParent, bWriteAccess: true);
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
						_editor.UpdateCells(_element, bRemove: true, bReset: false);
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

	public override LList<long> Redo(bool bUpdate)
	{
		LList<long> lList = new LList<long>();
		if (_nPos >= 0 && _element != null && _editor.GetImplementationObject(bToModify: true) != null)
		{
			ISFCElement element = GetElement(_idParent, bWriteAccess: true);
			ISFCContainer val = (ISFCContainer)(object)((element is ISFCContainer) ? element : null);
			if (val != null)
			{
				object obj = ((ICloneable)_element).Clone();
				ISFCElement val2 = (ISFCElement)((obj is ISFCElement) ? obj : null);
				if (val is ISFCBranch && _element is ISFCSegment)
				{
					((ISFCBranch)((val is ISFCBranch) ? val : null)).InsertSegment(_nPos, (ISFCSegment)(object)((val2 is ISFCSegment) ? val2 : null));
				}
				else if (val is ISFCSegment && _element is ISFCSegmentElement)
				{
					((ISFCSegment)((val is ISFCSegment) ? val : null)).InsertElement(_nPos, (ISFCSegmentElement)(object)((val2 is ISFCSegmentElement) ? val2 : null));
				}
				else
				{
					if (!(val is ISFCStep) || !(_element is ISFCActionAssociation))
					{
						throw new InvalidOperationException("Undoaction does contain invalid information");
					}
					((ISFCStep)((val is ISFCStep) ? val : null)).InsertActionAssociation(_nPos, (ISFCActionAssociation)(object)((val2 is ISFCActionAssociation) ? val2 : null));
				}
				ref ISFCElement element2 = ref _element;
				object obj2 = ((ICloneable)val2).Clone();
				element2 = (ISFCElement)((obj2 is ISFCElement) ? obj2 : null);
				_id = ((ISFCItem)_element).Id;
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
					_element.Accept((ISFCElementVisitor)(object)sFCIdCollector);
					lList.AddRange(sFCIdCollector.Ids);
				}
			}
		}
		return lList;
	}
}
