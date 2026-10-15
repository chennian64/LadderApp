#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.Utilities;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.CFCObject;

internal class RefactoringAddVariableVisitor : AbstractRefactoringVisitor
{
	private IList<Tuple<ICFCElement2, ICFCPin>> _itemsToPin = new LList<Tuple<ICFCElement2, ICFCPin>>();

	public RefactoringAddVariableVisitor(IDictionary<long, ICrossRefCollection> dict, ICFCImplementationObject impl)
		: base(dict, impl)
	{
	}

	protected override void DoActionFinal(ICFCImplementationObject item)
	{
		foreach (Tuple<ICFCElement2, ICFCPin> item3 in _itemsToPin)
		{
			TopologicalInsert(item3.Item1);
			if (item3.Item1 is CFCInputElement)
			{
				ICFCItem obj = ((ICFCElement)item3.Item1).Outputs[0];
				Connect((ICFCPin)(object)((obj is ICFCPin) ? obj : null), item3.Item2);
			}
			else if (item3.Item1 is CFCOutputElement)
			{
				ICFCPin item2 = item3.Item2;
				ICFCItem obj2 = ((ICFCElement)item3.Item1).Inputs[0];
				Connect(item2, (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null));
			}
		}
	}

	protected override void DoAction(ICFCElement item)
	{
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0085: Invalid comparison between Unknown and I4
		//IL_009d: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a3: Invalid comparison between Unknown and I4
		//IL_00bc: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ab: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b1: Invalid comparison between Unknown and I4
		//IL_02dd: Unknown result type (might be due to invalid IL or missing references)
		//IL_02e3: Invalid comparison between Unknown and I4
		//IL_01c4: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ca: Invalid comparison between Unknown and I4
		//IL_01db: Unknown result type (might be due to invalid IL or missing references)
		//IL_01e1: Invalid comparison between Unknown and I4
		//IL_027a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0280: Invalid comparison between Unknown and I4
		//IL_0390: Unknown result type (might be due to invalid IL or missing references)
		//IL_0396: Invalid comparison between Unknown and I4
		_dict.TryGetValue(((ICFCItem)item).Id, out _crossRefsInUse);
		if (_crossRefsInUse == null)
		{
			return;
		}
		AbstractCFCElement abstractCFCElement = item as AbstractCFCElement;
		foreach (ICrossReferenceNode item4 in (IEnumerable<ICrossReferenceNode>)_crossRefsInUse)
		{
			IRefactoringOperation obj = _crossRefsInUse[item4];
			IRefactoringAddVariableOperation val = (IRefactoringAddVariableOperation)(object)((obj is IRefactoringAddVariableOperation) ? obj : null);
			int nIndex = Math.Max(0, val.VariablePosition - 1);
			ICFCPin val2 = null;
			ICFCText val3 = (ICFCText)(object)new CFCText();
			val3.Text = val.Name;
			bool flag = false;
			string stText = (((int)val.CallParameterMode == 1) ? ST_REFACTOR : val.DefaultParameterValue);
			if ((int)val.VariableDeclaration.Scope == 2 || (int)val.VariableDeclaration.Scope == 4)
			{
				if (((Enum)val.VariableDeclaration.Flags).HasFlag((Enum)(object)(VarDeclarationFlags)1) && item is CFCBoxElement)
				{
					CFCParameter cFCParameter = new CFCParameter();
					cFCParameter.Identifier = val.Name;
					IScanner val4 = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(val.VariableDeclaration.Type, false, false, false, false);
					IParser obj2 = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateParser(val4);
					IType type = (IType)(object)((obj2 is IParser3) ? obj2 : null).ParseTypeDeclaration();
					cFCParameter.Type = type;
					if (!string.IsNullOrEmpty(val.DefaultParameterValue))
					{
						cFCParameter.Value = val.DefaultParameterValue;
					}
					else if (!string.IsNullOrEmpty(val.VariableDeclaration.InitValue))
					{
						cFCParameter.Value = val.VariableDeclaration.InitValue;
					}
					abstractCFCElement.Parameters.Add((ICFCItem)(object)cFCParameter);
					_bModified = true;
					continue;
				}
				if (nIndex > item.Inputs.Count)
				{
					nIndex = item.Inputs.Count;
				}
				flag = true;
				if (!(item is CFCSelectorElement))
				{
					val2 = (ICFCPin)(object)(((int)val.VariableDeclaration.Scope == 2) ? new CFCInputPin() : (((int)val.VariableDeclaration.Scope != 4) ? ((AbstractCFCPin)new CFCInputPin()) : ((AbstractCFCPin)new CFCInOutPin())));
				}
				else
				{
					flag = false;
					val2 = (ICFCPin)(object)new CFCOutputPin();
				}
				bool flag2 = item is CFCBoxElement;
				AddVariable((item is CFCSelectorElement) ? item.Outputs : item.Inputs, item.Texts, val2, val3, ref nIndex, (item is CFCSelectorElement) ? 1 : 0);
				Point location = (flag ? new Point(abstractCFCElement.Bounds.X - (((int)val.CallParameterMode == 1) ? 9 : 6), abstractCFCElement.Bounds.Y + nIndex + (flag2 ? 2 : 0)) : new Point(abstractCFCElement.Bounds.X + 10, abstractCFCElement.Bounds.Y + nIndex + (flag2 ? 2 : 0)));
				ICFCElement2 item2 = AddInputOutputElement(stText, location, abstractCFCElement.OwningPage, flag);
				_itemsToPin.Add(new Tuple<ICFCElement2, ICFCPin>(item2, val2));
			}
			else if ((int)val.VariableDeclaration.Scope == 3)
			{
				if (item is CFCComposerElement)
				{
					flag = true;
					val2 = (ICFCPin)(object)new CFCInputPin();
				}
				else
				{
					val2 = (ICFCPin)(object)new CFCOutputPin();
				}
				bool flag3 = item is CFCBoxElement;
				AddVariable(flag ? item.Inputs : item.Outputs, item.Texts, val2, val3, ref nIndex, (!flag) ? item.Inputs.Count : 0);
				Point location2 = (flag ? new Point(abstractCFCElement.Bounds.X - (((int)val.CallParameterMode == 1) ? 9 : 6), abstractCFCElement.Bounds.Y + nIndex + (flag3 ? 2 : 0)) : new Point(abstractCFCElement.Bounds.X + 10, abstractCFCElement.Bounds.Y + nIndex + (abstractCFCElement.EnEno ? 2 : 2)));
				ICFCElement2 item3 = AddInputOutputElement(stText, location2, abstractCFCElement.OwningPage, flag);
				_itemsToPin.Add(new Tuple<ICFCElement2, ICFCPin>(item3, val2));
				flag = true;
			}
			_bModified = true;
			for (int i = nIndex + 1; i < (flag ? item.Inputs.Count : item.Outputs.Count); i++)
			{
				if (flag)
				{
					ICFCConnection inputConnection = abstractCFCElement.GetInputConnection(i);
					if (inputConnection == null)
					{
						continue;
					}
					ICFCItem val5 = _impl.Find(inputConnection.SourcePinId);
					if (val5 != null && val5.OwningList != null && val5.OwningList.Owner is CFCInputElement)
					{
						int num = abstractCFCElement.Bounds.Y + abstractCFCElement.Inputs.Count + 2;
						_003F val6 = _impl;
						object owner = val5.OwningList.Owner;
						ICFCItem val7 = ((ICFCImplementationObject)val6).Find(((ICFCItem)((owner is ICFCItem) ? owner : null)).Id);
						if (val7.Bounds.Y < num)
						{
							val7.Bounds = new Rectangle(new Point(val7.Bounds.X, val7.Bounds.Y + 1), val7.Bounds.Size);
						}
					}
					continue;
				}
				foreach (ICFCConnection outputConnection in abstractCFCElement.GetOutputConnections(i))
				{
					ICFCItem val8 = _impl.Find(outputConnection.DestinationPinId);
					if (val8 != null && val8.OwningList != null && val8.OwningList.Owner is CFCOutputElement)
					{
						int num2 = Math.Max(abstractCFCElement.Bounds.Y + abstractCFCElement.Inputs.Count + 2, abstractCFCElement.Bounds.Y + abstractCFCElement.Outputs.Count + 2);
						_003F val9 = _impl;
						object owner2 = val8.OwningList.Owner;
						ICFCItem val10 = ((ICFCImplementationObject)val9).Find(((ICFCItem)((owner2 is ICFCItem) ? owner2 : null)).Id);
						if (val10.Bounds.Y < num2)
						{
							val10.Bounds = new Rectangle(new Point(val10.Bounds.X, val10.Bounds.Y + 1), val10.Bounds.Size);
						}
					}
				}
			}
		}
	}

	private void Connect(ICFCPin sourcePin, ICFCPin destinationPin)
	{
		CFCConnection cFCConnection = new CFCConnection();
		cFCConnection.SourcePin = sourcePin;
		cFCConnection.DestinationPin = destinationPin;
		_impl.Items.Add((ICFCItem)(object)cFCConnection);
	}

	private ICFCElement2 AddInputOutputElement(string stText, Point location, ICFCPage owningPage, bool bInput)
	{
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		ICFCElement2 val = null;
		val = (ICFCElement2)(object)((!bInput) ? ((AbstractCFCElement)new CFCOutputElement()) : ((AbstractCFCElement)new CFCInputElement()));
		((ICFCText)((ICFCElement)val).Texts[0]).Text = stText;
		((ICFCItem)val).Bounds = new Rectangle(location, Size.Empty);
		val.OwningPage = owningPage;
		return val;
	}

	private void TopologicalInsert(ICFCElement2 element)
	{
		Debug.Assert(element != null);
		int num = -1;
		long owningPageId = element.OwningPageId;
		if (_impl.Items.Count == 0)
		{
			num = 0;
		}
		else
		{
			int num2 = -1;
			int num3 = -1;
			int num4 = -1;
			int num5 = -1;
			int num6 = -1;
			int num7 = -1;
			int num8 = 0;
			for (int i = 0; i < _impl.Items.Count; i++)
			{
				ICFCItem obj = _impl.Items[i];
				ICFCElement2 val = (ICFCElement2)(object)((obj is ICFCElement2) ? obj : null);
				if (val == null || val.OwningPageId != owningPageId)
				{
					continue;
				}
				int x = ((ICFCItem)val).Bounds.X;
				int num9 = ((ICFCItem)val).Bounds.Y - ((ICFCItem)element).Bounds.Y;
				if ((num9 > 0 && num9 < num3) || (num9 > 0 && num3 < 0))
				{
					num3 = num9;
					num6 = i;
				}
				if ((num9 > 0 && num9 < num4) || (num9 > 0 && num4 < 0))
				{
					if (num9 == num4)
					{
						if (x < num5)
						{
							num8 = i;
						}
					}
					else
					{
						num8 = i;
					}
					num4 = num9;
					num5 = x;
				}
				if (num9 == 0)
				{
					num3 = 0;
					int num10 = x - ((ICFCItem)element).Bounds.X;
					if ((num10 > 0 && num10 < num2) || (num10 > 0 && num2 < 0))
					{
						num2 = num10;
						num7 = i;
					}
				}
			}
			num = ((num3 > 0) ? ((num4 <= 0) ? num6 : num8) : ((num3 != 0) ? (-1) : ((num2 > 0) ? num7 : ((num4 <= 0) ? (-1) : num8))));
		}
		if (num == -1)
		{
			if (owningPageId == -1)
			{
				num = _impl.Items.Count;
			}
			else
			{
				for (num = _impl.Items.IndexOf(owningPageId) + 1; num < _impl.Items.Count && !(_impl.Items[num] is ICFCPage); num++)
				{
				}
			}
		}
		Debug.Assert(num >= 0);
		_impl.Items.Add((ICFCItem)(object)element);
	}

	private void AddVariable(ICFCItemList pins, ICFCItemList texts, ICFCPin pin, ICFCText text, ref int nIndex, int nOutputOffset)
	{
		if (nIndex < pins.Count)
		{
			pins.Insert(nIndex, (ICFCItem)(object)pin);
			texts.Insert(nIndex + nOutputOffset, (ICFCItem)(object)text);
			return;
		}
		if (nIndex > pins.Count)
		{
			nIndex = pins.Count;
		}
		pins.Add((ICFCItem)(object)pin);
		texts.Insert(nIndex + nOutputOffset, (ICFCItem)(object)text);
	}
}
