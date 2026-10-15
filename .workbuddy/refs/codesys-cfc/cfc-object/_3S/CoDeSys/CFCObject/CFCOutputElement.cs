#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{8D9E2B78-3EFE-4fe4-8160-F3A7381DDD8F}")]
[StorageVersion("3.3.0.0")]
public class CFCOutputElement : AbstractCFCElement
{
	private ICFCItemList _inputs;

	private ICFCItemList _texts;

	public override int MinInputPinCount => 1;

	public override int MaxInputPinCount => 1;

	public override int MinOutputPinCount => 0;

	public override int MaxOutputPinCount => 0;

	public override bool HasEnEno => false;

	public override bool EnEno
	{
		get
		{
			return false;
		}
		set
		{
		}
	}

	public override KindOfCall KindOfCall
	{
		get
		{
			return (KindOfCall)0;
		}
		set
		{
		}
	}

	public override ICFCItemList Inputs => _inputs;

	public override ICFCItemList Outputs => (ICFCItemList)(object)CFCItemList.Empty;

	public override ICFCItemList Texts => _texts;

	public override ICFCItemList Parameters => null;

	public override ICFCItemList Items => null;

	public override string Declarations => null;

	public override string Statements
	{
		get
		{
			//IL_00d8: Unknown result type (might be due to invalid IL or missing references)
			//IL_00dd: Unknown result type (might be due to invalid IL or missing references)
			//IL_00df: Unknown result type (might be due to invalid IL or missing references)
			//IL_00f2: Expected I4, but got Unknown
			//IL_00f8: Unknown result type (might be due to invalid IL or missing references)
			//IL_00fe: Invalid comparison between Unknown and I4
			//IL_0177: Unknown result type (might be due to invalid IL or missing references)
			//IL_017c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0182: Invalid comparison between Unknown and I4
			ICFCConnection inputConnection = GetInputConnection(0);
			string text = ((inputConnection != null) ? ((ICFCItem)inputConnection).GetExpression(0) : null);
			if (text == null)
			{
				string stError = string.Format(Strings.ExpressionExpectedAtTheInputOfTheOutput, Text.Text);
				return $"{base.PositionPragma}{AbstractCFCItem.GetErrorPragma(stError)}";
			}
			ICFCPin sourcePin = inputConnection.SourcePin;
			ICFCElement val = null;
			string text2 = null;
			if (sourcePin != null && ((ICFCItem)sourcePin).OwningList != null)
			{
				object owner = ((ICFCItem)sourcePin).OwningList.Owner;
				val = (ICFCElement)((owner is ICFCElement) ? owner : null);
			}
			if (val != null && val.HasEnEno && val.EnEno)
			{
				text2 = ((ICFCItem)val).GetExpression(0);
				if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)2, (ushort)1, (ushort)20) && val.Outputs.IndexOf((ICFCItem)(object)sourcePin) == 0)
				{
					text2 = null;
				}
			}
			string arg = ((!Input.Negated) ? text : $"NOT({text})");
			SetReset setReset = Input.SetReset;
			string text3;
			switch ((int)setReset)
			{
			default:
				Debug.Assert((int)Input.SetReset == 0);
				text3 = $"{Text.Text} := {arg};";
				break;
			case 1:
				text3 = $"{Text.Text} S= {arg};";
				break;
			case 2:
				text3 = $"{Text.Text} R= {arg};";
				break;
			}
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0) || !(Input is ICFCPin2) || (int)((ICFCPin2)Input).SetResetRef != 3)
			{
				return string.Format(arg1: (text2 == null) ? text3 : $"IF {text2} THEN {text3} END_IF", format: "{0}{1} ", arg0: base.PositionPragma);
			}
			return $"{base.PositionPragma}{AbstractCFCItem.GetErrorPragma(Strings.RefAssignNotSupported)}";
		}
	}

	private SetResetRef SetResetRef
	{
		get
		{
			//IL_0024: Unknown result type (might be due to invalid IL or missing references)
			//IL_0013: Unknown result type (might be due to invalid IL or missing references)
			//IL_0018: Unknown result type (might be due to invalid IL or missing references)
			if (Input is ICFCPin2)
			{
				return ((ICFCPin2)Input).SetResetRef;
			}
			return (SetResetRef)Input.SetReset;
		}
	}

	public override string StatementsNoErrors
	{
		get
		{
			//IL_00ab: Unknown result type (might be due to invalid IL or missing references)
			//IL_00b0: Unknown result type (might be due to invalid IL or missing references)
			//IL_00b2: Unknown result type (might be due to invalid IL or missing references)
			//IL_00c5: Expected I4, but got Unknown
			//IL_00cb: Unknown result type (might be due to invalid IL or missing references)
			//IL_00d1: Invalid comparison between Unknown and I4
			ICFCConnection inputConnection = GetInputConnection(0);
			string text = ((inputConnection != null) ? ((ICFCItem)inputConnection).GetExpression(0) : "ExpressionExpectedAtTheInputOfTheOutput");
			ICFCPin val = ((inputConnection != null) ? inputConnection.SourcePin : null);
			ICFCElement val2 = null;
			string text2 = null;
			if (val != null && ((ICFCItem)val).OwningList != null)
			{
				object owner = ((ICFCItem)val).OwningList.Owner;
				val2 = (ICFCElement)((owner is ICFCElement) ? owner : null);
			}
			if (val2 != null && val2.HasEnEno && val2.EnEno)
			{
				text2 = ((ICFCItem)val2).GetExpression(0);
				if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)2, (ushort)1, (ushort)20) && val2.Outputs.IndexOf((ICFCItem)(object)val) == 0)
				{
					text2 = null;
				}
			}
			string arg = ((!Input.Negated) ? text : $"NOT({text})");
			SetReset setReset = Input.SetReset;
			string text3;
			switch ((int)setReset)
			{
			default:
				Debug.Assert((int)Input.SetReset == 0);
				text3 = $"{Text.Text} := {arg};";
				break;
			case 1:
				text3 = $"{Text.Text} S= {arg};";
				break;
			case 2:
				text3 = $"{Text.Text} R= {arg};";
				break;
			}
			if (text2 != null)
			{
				return $"IF {text2} THEN {text3} END_IF";
			}
			return text3;
		}
	}

	public override string FullStatementsNotImplicit => null;

	public override string PragmaStatements => null;

	public override bool HasExecutionOrder => true;

	public override IInputAssistantCategory[] InputAssistantCategories => GetInputAssistantCategories();

	[DefaultSerialization("Input")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ICFCPin Input
	{
		get
		{
			//IL_000c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Expected O, but got Unknown
			return (ICFCPin)_inputs[0];
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (_inputs.Count == 0)
			{
				_inputs.Add((ICFCItem)(object)value);
			}
			else
			{
				_inputs[0] = (ICFCItem)(object)value;
			}
		}
	}

	[DefaultSerialization("Text")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ICFCText Text
	{
		get
		{
			//IL_000c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Expected O, but got Unknown
			return (ICFCText)_texts[0];
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (_texts.Count == 0)
			{
				_texts.Add((ICFCItem)(object)value);
			}
			else
			{
				_texts[0] = (ICFCItem)(object)value;
			}
		}
	}

	public CFCOutputElement()
	{
		_inputs = (ICFCItemList)(object)new CFCItemList();
		_inputs.Owner = this;
		_texts = (ICFCItemList)(object)new CFCItemList();
		_texts.Owner = this;
		Input = (ICFCPin)(object)new CFCInputPinWithSetReset();
		Text = (ICFCText)(object)new CFCText();
	}

	public override string GetContentString(ref short nOffset, ref int nLength, bool bWord)
	{
		return null;
	}

	public override IStatement GetDeclarations(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override IStatement GetStatements(ICFCLanguageModelBuilder builder)
	{
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		//IL_003b: Invalid comparison between Unknown and I4
		//IL_00e2: Unknown result type (might be due to invalid IL or missing references)
		ICFCConnection inputConnection = GetInputConnection(0);
		IExpression expressionForItem = builder.GetExpressionForItem((ICFCItem)(object)inputConnection, 0);
		if (expressionForItem == null)
		{
			return builder.CreateErrorStatement(Strings.ExpressionExpectedAtTheInputOfTheOutput, new object[1] { Text.Text });
		}
		if ((int)SetResetRef == 3 && builder.IsExpressionForItemAnImplicitVariable((ICFCItem)(object)inputConnection, 0))
		{
			return builder.CreateErrorStatement(Strings.RefAssignNeedsLValue, new object[0]);
		}
		ICFCPin sourcePin = inputConnection.SourcePin;
		ICFCElement val = null;
		IExpression val2 = null;
		if (sourcePin != null && ((ICFCItem)sourcePin).OwningList != null)
		{
			object owner = ((ICFCItem)sourcePin).OwningList.Owner;
			val = (ICFCElement)((owner is ICFCElement) ? owner : null);
		}
		if (val != null && val.HasEnEno && val.EnEno)
		{
			val2 = builder.GetExpressionForItem((ICFCItem)(object)val, 0);
			if (val.Outputs.IndexOf((ICFCItem)(object)sourcePin) == 0)
			{
				val2 = null;
			}
		}
		IExpression val3 = builder.CreateExpression(Text.Text);
		IExpression val4 = expressionForItem;
		if (Input.Negated)
		{
			val4 = (IExpression)(object)builder.CreateNegatedExpression(val4);
		}
		IStatement val5 = builder.CreateAssignmentStatement(val3, val4, SetResetRef, false);
		IStatement result = val5;
		if (val2 != null)
		{
			result = (IStatement)(object)builder.CreateIfStatement(val2, val5);
		}
		return result;
	}

	public override IStatement GetPragmaStatements(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override string GetExpression(int nIndex)
	{
		return null;
	}

	public override IExpression GetExpression(ICFCLanguageModelBuilder builder, int index)
	{
		return null;
	}

	public override bool IsExpressionAnImplicitVariable(ICFCLanguageModelBuilder builder, int index)
	{
		return false;
	}

	private IInputAssistantCategory[] GetInputAssistantCategories()
	{
		IInputAssistantCategory[] array = new IInputAssistantCategory[1];
		IVariablesInputAssistantCategory val = APEnvironment.CreateVariablesInputAssistantCategory();
		((IInputAssistantCategory2)val).SetFlag((CategoryFlags)1, false);
		array[0] = (IInputAssistantCategory)val;
		return (IInputAssistantCategory[])(object)array;
	}

	public override IInputAssistantCategory[] GetInputAssistantCategoriesForText(ICFCText text)
	{
		return GetInputAssistantCategories();
	}
}
