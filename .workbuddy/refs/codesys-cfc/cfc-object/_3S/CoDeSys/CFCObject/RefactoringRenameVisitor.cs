using System;
using System.Collections.Generic;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

internal class RefactoringRenameVisitor : AbstractRefactoringVisitor
{
	public RefactoringRenameVisitor(IDictionary<long, ICrossRefCollection> dict, ICFCImplementationObject impl)
		: base(dict, impl)
	{
	}

	private void ReplaceParamater(ICFCParameter parameter, string stReplacement, short nPositionOffset, int length)
	{
		if (parameter == null)
		{
			throw new ArgumentNullException("parameter");
		}
		parameter.Identifier = parameter.Identifier.Remove(nPositionOffset, length);
		parameter.Identifier = parameter.Identifier.Insert(nPositionOffset, stReplacement);
	}

	protected override void DoAction(ICFCElement item)
	{
		_dict.TryGetValue(((ICFCItem)item).Id, out _crossRefsInUse);
		_crossRefsInUse = null;
		_refactoredItems.Clear();
	}

	protected override void DoAction(ICFCParameter item)
	{
		//IL_010e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0115: Invalid comparison between Unknown and I4
		//IL_0199: Unknown result type (might be due to invalid IL or missing references)
		//IL_0123: Unknown result type (might be due to invalid IL or missing references)
		//IL_0130: Unknown result type (might be due to invalid IL or missing references)
		ICrossRefCollection value = null;
		if (_crossRefsInUse == null && ((ICFCItem)item).OwningList != null && ((ICFCItem)item).OwningList.Owner != null && ((ICFCItem)item).OwningList.Owner is ICFCItem && _dict.TryGetValue(((ICFCItem)/*isinst with value type is only supported in some contexts*/).Id, out value))
		{
			_refactoredItems.Clear();
			_crossRefsInUse = value;
		}
		if (_crossRefsInUse == null && _dict.TryGetValue(((ICFCItem)item).Id, out value))
		{
			_refactoredItems.Clear();
			_crossRefsInUse = value;
		}
		if (_crossRefsInUse == null)
		{
			return;
		}
		foreach (ICrossReferenceNode item2 in (IEnumerable<ICrossReferenceNode>)_crossRefsInUse)
		{
			IRefactoringOperation obj = _crossRefsInUse[item2];
			IRefactoringRenameOperation val = (IRefactoringRenameOperation)(object)((obj is IRefactoringRenameOperation) ? obj : null);
			if (val == null)
			{
				continue;
			}
			if (_refactoredItems.Contains(((ICFCItem)item).Id))
			{
				break;
			}
			PositionHelper.SplitPosition(((IMessage)item2).Position, out var _, out var nPositionOffset);
			string newName = val.NewName;
			string oldName = val.OldName;
			if ((int)item2.AccessInfo.Access == 16)
			{
				continue;
			}
			if (item2 is ICrossReferenceNode2 && ((ICrossReferenceNode2)item2).Shadowed)
			{
				string shadowedNewText = ((ICrossReferenceNode2)item2).ShadowedNewText;
				if (!string.IsNullOrEmpty(shadowedNewText) && CanChangeText(item.Identifier, newName, shadowedNewText, nPositionOffset, ((IMessage)item2).Length))
				{
					ReplaceParamater(item, shadowedNewText, nPositionOffset, ((IMessage)item2).Length);
					_bModified |= true;
					_refactoredItems.Add(((ICFCItem)item).Id);
				}
			}
			else if (((Enum)item2.MatchType).HasFlag((Enum)(object)(CrossReferenceMatchType)1) && CanChangeText(item.Identifier, oldName, newName, nPositionOffset, ((IMessage)item2).Length))
			{
				ReplaceParamater(item, newName, nPositionOffset, ((IMessage)item2).Length);
				_bModified |= true;
				_refactoredItems.Add(((ICFCItem)item).Id);
			}
		}
	}

	protected override void DoAction(ICFCText item)
	{
		//IL_010a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0111: Invalid comparison between Unknown and I4
		//IL_0135: Unknown result type (might be due to invalid IL or missing references)
		//IL_01bb: Unknown result type (might be due to invalid IL or missing references)
		//IL_029f: Unknown result type (might be due to invalid IL or missing references)
		//IL_01cb: Unknown result type (might be due to invalid IL or missing references)
		//IL_01d8: Unknown result type (might be due to invalid IL or missing references)
		//IL_0164: Unknown result type (might be due to invalid IL or missing references)
		//IL_016b: Invalid comparison between Unknown and I4
		//IL_016f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0176: Invalid comparison between Unknown and I4
		ICrossRefCollection value = null;
		if (_crossRefsInUse == null && ((ICFCItem)item).OwningList != null && ((ICFCItem)item).OwningList.Owner != null && ((ICFCItem)item).OwningList.Owner is ICFCItem && _dict.TryGetValue(((ICFCItem)/*isinst with value type is only supported in some contexts*/).Id, out value))
		{
			_refactoredItems.Clear();
			_crossRefsInUse = value;
		}
		if (_crossRefsInUse == null && _dict.TryGetValue(((ICFCItem)item).Id, out value))
		{
			_refactoredItems.Clear();
			_crossRefsInUse = value;
		}
		if (_crossRefsInUse == null)
		{
			return;
		}
		foreach (ICrossReferenceNode item2 in (IEnumerable<ICrossReferenceNode>)_crossRefsInUse)
		{
			IRefactoringOperation obj = _crossRefsInUse[item2];
			IRefactoringRenameOperation val = (IRefactoringRenameOperation)(object)((obj is IRefactoringRenameOperation) ? obj : null);
			if (_refactoredItems.Contains(((ICFCItem)item).Id))
			{
				break;
			}
			if (val == null || !item.Modifiable)
			{
				continue;
			}
			string newName = val.NewName;
			string oldName = val.OldName;
			if ((int)item2.AccessInfo.Access == 16 || (val is IRefactoringRenameSignatureOperation && Common.IsInstanceText(item)))
			{
				continue;
			}
			ISignature val2 = null;
			if (val is IRefactoringRenameSignatureOperation)
			{
				val2 = ((IRefactoringRenameOperation)(IRefactoringRenameSignatureOperation)val).Signature;
				if (val2 != null && Common.IsInputOrOutputText(item) && val2.OrgName.Equals(item.Text, StringComparison.OrdinalIgnoreCase) && (int)val2.POUType != 118 && (int)val2.POUType != 87)
				{
					break;
				}
			}
			ICFCItem val3 = null;
			if (item != null && ((ICFCItem)item).OwningList != null && ((ICFCItem)item).OwningList.Owner is ICFCItem)
			{
				object owner = ((ICFCItem)item).OwningList.Owner;
				val3 = (ICFCItem)((owner is ICFCItem) ? owner : null);
			}
			if (item2 is ICrossReferenceNode2 && ((ICrossReferenceNode2)item2).Shadowed)
			{
				string shadowedNewText = ((ICrossReferenceNode2)item2).ShadowedNewText;
				string shadowedOldText = ((ICrossReferenceNode2)item2).ShadowedOldText;
				if (!string.IsNullOrEmpty(shadowedNewText) && CanChangeText(item.Text, shadowedOldText, shadowedNewText, ((IMessage)item2).PositionOffset, ((IMessage)item2).Length))
				{
					if (Common.IsInputOrOutputText((ICFCElement)(object)((val3 is ICFCElement) ? val3 : null), item))
					{
						ReplaceText(item, newName, ((IMessage)item2).PositionOffset, ((IMessage)item2).Length);
					}
					else
					{
						ReplaceText(item, shadowedNewText, ((IMessage)item2).PositionOffset, ((IMessage)item2).Length);
					}
					_bModified |= true;
				}
				continue;
			}
			if (val3 is CFCSelectorElement && val2 != null && ((CFCSelectorElement)(object)val3).Texts[0] is CFCText cFCText && cFCText.Text.Equals(oldName, StringComparison.InvariantCultureIgnoreCase))
			{
				item = (ICFCText)(object)cFCText;
			}
			if (!((Enum)item2.MatchType).HasFlag((Enum)(object)(CrossReferenceMatchType)1))
			{
				continue;
			}
			if (CanChangeText(item.Text, oldName, newName, ((IMessage)item2).PositionOffset, ((IMessage)item2).Length))
			{
				ReplaceText(item, newName, ((IMessage)item2).PositionOffset, ((IMessage)item2).Length);
				_bModified |= true;
			}
			else if (!item.Text.Equals(newName, StringComparison.OrdinalIgnoreCase) && !Common.IsInstanceText(item))
			{
				string text = item.Text;
				int num = item.Text.IndexOf(oldName);
				if (num >= 0)
				{
					text = text.Remove(num, oldName.Length);
					text = text.Insert(num, newName);
					item.Text = text;
					_bModified |= true;
					_refactoredItems.Add(((ICFCItem)item).Id);
				}
			}
		}
	}
}
