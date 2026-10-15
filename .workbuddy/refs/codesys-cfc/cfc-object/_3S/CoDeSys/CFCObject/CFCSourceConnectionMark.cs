using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{CFA51168-A508-4D4F-A62D-D65BD44A895B}")]
[StorageVersion("3.5.0.0")]
public class CFCSourceConnectionMark : AbstractCFCElement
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

	public override string Statements => null;

	public override string StatementsNoErrors => null;

	public override string FullStatementsNotImplicit => null;

	public override string PragmaStatements
	{
		get
		{
			if (GetInputConnection(0) == null)
			{
				string stError = string.Format(Strings.ExpressionExpectedAtTheInputOfTheSourceConnectionMark, Name);
				return $"{base.PositionPragma}{AbstractCFCItem.GetErrorPragma(stError)}";
			}
			return null;
		}
	}

	public override bool HasExecutionOrder => false;

	public override IInputAssistantCategory[] InputAssistantCategories => (IInputAssistantCategory[])(object)new IInputAssistantCategory[1]
	{
		new ConnectionMarksInputAssistantCategory()
	};

	internal string Name
	{
		get
		{
			if (Text == null)
			{
				return null;
			}
			return Text.Text;
		}
	}

	[DefaultSerialization("Input")]
	[StorageVersion("3.5.0.0")]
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
	[StorageVersion("3.5.0.0")]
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

	public CFCSourceConnectionMark()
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
		return null;
	}

	public override IStatement GetPragmaStatements(ICFCLanguageModelBuilder builder)
	{
		if (GetInputConnection(0) == null)
		{
			return builder.CreateErrorStatement(Strings.ExpressionExpectedAtTheInputOfTheSourceConnectionMark, new object[1] { Name });
		}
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

	public override IInputAssistantCategory[] GetInputAssistantCategoriesForText(ICFCText text)
	{
		return InputAssistantCategories;
	}
}
