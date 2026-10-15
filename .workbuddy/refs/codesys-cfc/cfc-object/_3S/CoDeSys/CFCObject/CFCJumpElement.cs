using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{404FA8FC-32E0-49d9-B784-1152D85CE7B3}")]
[StorageVersion("3.3.0.0")]
public class CFCJumpElement : AbstractCFCElement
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
			ICFCConnection inputConnection = GetInputConnection(0);
			string text = ((inputConnection != null) ? ((ICFCItem)inputConnection).GetExpression(0) : null);
			if (text == null)
			{
				string stError = string.Format(Strings.ExpressionExpectedAtTheInputOfTheJump, Text.Text);
				return $"{base.PositionPragma}{AbstractCFCItem.GetErrorPragma(stError)}";
			}
			return string.Format(arg1: (!Input.Negated) ? $"IF {text} THEN {{cfc_conditional_statement}} {{nobp}} JMP {Text.Text}; {{bp}} END_IF " : $"IF NOT({text}) THEN {{cfc_conditional_statement}} {{nobp}} JMP {Text.Text}; {{bp}} END_IF ", format: "{0}{1}", arg0: base.PositionPragma);
		}
	}

	public override string StatementsNoErrors
	{
		get
		{
			ICFCConnection inputConnection = GetInputConnection(0);
			string arg = ((inputConnection != null) ? ((ICFCItem)inputConnection).GetExpression(0) : "ExpressionExpectedAtTheInputOfTheJump");
			if (Input.Negated)
			{
				return $"IF NOT({arg}) THEN {{cfc_conditional_statement}} {{nobp}} JMP {Text.Text}; {{bp}} END_IF ";
			}
			return $"IF {arg} THEN {{cfc_conditional_statement}} {{nobp}} JMP {Text.Text}; {{bp}} END_IF ";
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

	public CFCJumpElement()
	{
		_inputs = (ICFCItemList)(object)new CFCItemList();
		_inputs.Owner = this;
		_texts = (ICFCItemList)(object)new CFCItemList();
		_texts.Owner = this;
		Input = (ICFCPin)(object)new CFCInputPin();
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
		ICFCConnection inputConnection = GetInputConnection(0);
		IExpression val = builder.GetExpressionForItem((ICFCItem)(object)inputConnection, 0);
		if (val == null)
		{
			return builder.CreateErrorStatement(Strings.ExpressionExpectedAtTheInputOfTheJump, new object[1] { Text.Text });
		}
		if (Input.Negated)
		{
			val = (IExpression)(object)builder.CreateNegatedExpression(val);
		}
		IStatement val2 = (IStatement)(object)builder.CreateJumpStatement(Text.Text);
		return (IStatement)(object)builder.CreateIfStatement(val, val2);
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
		return (IInputAssistantCategory[])(object)new IInputAssistantCategory[1] { (IInputAssistantCategory)APEnvironment.CreateLabelsInputAssistantCategory() };
	}

	public override IInputAssistantCategory[] GetInputAssistantCategoriesForText(ICFCText text)
	{
		return GetInputAssistantCategories();
	}
}
