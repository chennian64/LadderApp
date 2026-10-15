using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{F7F87748-4E00-446f-A611-911D09BA7BCC}")]
[StorageVersion("3.3.0.0")]
public class CFCSelectorElement : AbstractCFCElement
{
	private ICFCItemList _inputs;

	private ICFCItemList _outputs;

	private ICFCItemList _texts;

	public override int MinInputPinCount => 1;

	public override int MaxInputPinCount => 1;

	public override int MinOutputPinCount => 0;

	public override int MaxOutputPinCount => int.MaxValue;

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

	public override ICFCItemList Outputs => _outputs;

	public override ICFCItemList Texts => _texts;

	public override ICFCItemList Parameters => null;

	public override ICFCItemList Items => null;

	public override string Declarations => null;

	public override string Statements => null;

	public override string StatementsNoErrors => null;

	public override string FullStatementsNotImplicit => null;

	public override string PragmaStatements
	{
		get
		{
			if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)3, (ushort)1, (ushort)0))
			{
				LStringBuilder lStringBuilder = new LStringBuilder();
				lStringBuilder.AppendFormat("{0}{{assert(NOT isenumtype({1}), '{2}')}}", base.PositionPragma, Name, Strings.SelectorNotSupportedForEnums);
				if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
				{
					if (Input.Negated)
					{
						lStringBuilder.Append(AbstractCFCItem.GetErrorPragma(Strings.CannotNegateTheInputOfASelector));
					}
					ICFCConnection inputConnection = GetInputConnection(0);
					if (((inputConnection != null) ? ((ICFCItem)inputConnection).GetExpression(0) : null) == null)
					{
						lStringBuilder.Append(AbstractCFCItem.GetErrorPragma(Strings.ExpressionExpectedAtTheInputOfTheSelector));
					}
				}
				return lStringBuilder.ToString();
			}
			return null;
		}
	}

	public override bool HasExecutionOrder => false;

	private string Name
	{
		get
		{
			//IL_001a: Unknown result type (might be due to invalid IL or missing references)
			if (Texts.Count > 0)
			{
				return ((ICFCText)Texts[0]).Text;
			}
			return null;
		}
	}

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

	[DefaultSerialization("Outputs")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ICFCItemList TheOutputs
	{
		get
		{
			return _outputs;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (value.Owner != null)
			{
				throw new ArgumentException("The list is already owned by another object.");
			}
			if (_outputs != null)
			{
				_outputs.Owner = null;
			}
			_outputs = value;
			_outputs.Owner = this;
		}
	}

	[DefaultSerialization("Texts")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ICFCItemList TheTexts
	{
		get
		{
			return _texts;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (value.Owner != null)
			{
				throw new ArgumentException("The list is already owned by another object.");
			}
			if (_texts != null)
			{
				_texts.Owner = null;
			}
			_texts = value;
			_texts.Owner = this;
		}
	}

	public CFCSelectorElement()
	{
		_inputs = (ICFCItemList)(object)new CFCItemList();
		_inputs.Owner = this;
		_outputs = (ICFCItemList)(object)new CFCItemList();
		_outputs.Owner = this;
		_texts = (ICFCItemList)(object)new CFCItemList();
		_texts.Owner = this;
		Input = (ICFCPin)(object)new CFCInputPin();
		CFCText cFCText = new CFCText
		{
			Modifiable = true
		};
		_texts.Add((ICFCItem)(object)cFCText);
	}

	public override string GetContentString(ref short nOffset, ref int nLength, bool bWord)
	{
		ICFCItem obj = _texts[0];
		ICFCText val = (ICFCText)(object)((obj is ICFCText) ? obj : null);
		if (val != null)
		{
			string text = val.Text;
			if (nLength == 0)
			{
				if (bWord)
				{
					if (nOffset < text.Length)
					{
						int num = TextUtilities.FindWordStart(text, nOffset, null);
						int num2 = TextUtilities.FindWordEnd(text, nOffset, null);
						nOffset = (short)num;
						nLength = num2 - num;
						return text.Substring(nOffset, nLength);
					}
					return null;
				}
				nOffset = 0;
				nLength = text.Length;
				return text;
			}
			nLength = Math.Min(nLength, text.Length + nOffset);
			return text.Substring(nOffset, nLength);
		}
		return null;
	}

	public override IStatement GetDeclarations(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override IStatement GetStatements(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override IStatement GetPragmaStatements(ICFCLanguageModelBuilder builder)
	{
		ISequenceStatement val = builder.CreateSequenceStatement();
		if (builder.IsValidTypeSpecification(Name))
		{
			IStatement val2 = builder.CreateNotIsEnumTypeAssertionStatement(Name, Strings.SelectorNotSupportedForEnums);
			val.AddStatement(val2);
			if (Input.Negated)
			{
				IStatement val3 = builder.CreateErrorStatement(Strings.CannotNegateTheInputOfASelector, new object[0]);
				val.AddStatement(val3);
			}
			ICFCConnection inputConnection = GetInputConnection(0);
			if (builder.GetExpressionForItem((ICFCItem)(object)inputConnection, 0) == null)
			{
				IStatement val4 = builder.CreateErrorStatement(Strings.ExpressionExpectedAtTheInputOfTheSelector, new object[0]);
				val.AddStatement(val4);
			}
		}
		else
		{
			string text = string.Format(Strings.UnknownTypeForSelector, Name);
			IStatement val5 = builder.CreateErrorStatement(text, new object[0]);
			val.AddStatement(val5);
		}
		return (IStatement)(object)val;
	}

	public override string GetExpression(int nIndex)
	{
		ICFCConnection inputConnection = GetInputConnection(0);
		string text = ((inputConnection != null) ? ((ICFCItem)inputConnection).GetExpression(0) : null);
		if (text != null)
		{
			if (Input.Negated)
			{
				return AbstractCFCItem.GetErrorPragma(Strings.CannotNegateTheInputOfASelector);
			}
			if (GetOutput(nIndex).Negated)
			{
				return $"NOT({text}.{GetOutputText(nIndex)})";
			}
			return $"{text}.{GetOutputText(nIndex)}";
		}
		return AbstractCFCItem.GetErrorPragma(Strings.ExpressionExpectedAtTheInputOfTheSelector);
	}

	public override IExpression GetExpression(ICFCLanguageModelBuilder builder, int index)
	{
		ICFCConnection inputConnection = GetInputConnection(0);
		IExpression expressionForItem = builder.GetExpressionForItem((ICFCItem)(object)inputConnection, 0);
		if (expressionForItem == null)
		{
			return builder.CreateExpression(AbstractCFCItem.GetErrorPragma(Strings.ExpressionExpectedAtTheInputOfTheSelector));
		}
		if (Input.Negated)
		{
			return builder.CreateExpression(AbstractCFCItem.GetErrorPragma(Strings.CannotNegateTheInputOfASelector));
		}
		IExpression val = builder.CreateCompoAccessExpression(((IExprement)expressionForItem).ToString(), GetOutputText(index));
		if (GetOutput(index).Negated)
		{
			val = (IExpression)(object)builder.CreateNegatedExpression(val);
		}
		return val;
	}

	public override bool IsExpressionAnImplicitVariable(ICFCLanguageModelBuilder builder, int index)
	{
		return false;
	}

	private IInputAssistantCategory[] GetInputAssistantCategories()
	{
		IInputAssistantCategory[] array = (IInputAssistantCategory[])(object)new IInputAssistantCategory[1];
		IStructuredTypesInputAssistantCategory val = APEnvironment.CreateStructuredTypesInputAssistantCategory();
		val.POUTypes = (Operator[])(object)new Operator[2]
		{
			(Operator)103,
			(Operator)88
		};
		((IInputAssistantCategory2)val).SetFlag((CategoryFlags)2, false);
		array[0] = (IInputAssistantCategory)(object)val;
		return array;
	}

	public override IInputAssistantCategory[] GetInputAssistantCategoriesForText(ICFCText text)
	{
		if (text == null)
		{
			throw new ArgumentNullException("text");
		}
		long num = ((Texts.Count > 0) ? Texts[0].Id : (-1));
		if (((ICFCItem)text).Id != num)
		{
			return null;
		}
		return GetInputAssistantCategories();
	}

	private ICFCPin GetOutput(int nIndex)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		return (ICFCPin)_outputs[nIndex];
	}

	private string GetOutputText(int nIndex)
	{
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		if (nIndex >= 0 && nIndex < Texts.Count - 1)
		{
			return ((ICFCText)Texts[nIndex + 1]).Text;
		}
		return null;
	}
}
