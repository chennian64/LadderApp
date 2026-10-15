using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{CCD3E0F5-8AE3-4237-8D37-0CF1C2D18184}")]
[StorageVersion("3.5.0.0")]
public class CFCPage : AbstractCFCItem, ICFCPage, ICFCItem, IGenericObject, IArchivable, ICloneable, IComparable
{
	private ICFCItemList _texts;

	[DefaultSerialization("MarginWidth")]
	[StorageVersion("3.5.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private int _marginWidth;

	public override string Declarations => null;

	public override string Statements => null;

	public override string StatementsNoErrors => null;

	public override string FullStatementsNotImplicit => null;

	public override string PragmaStatements => null;

	public override bool HasExecutionOrder => false;

	public override IInputAssistantCategory[] InputAssistantCategories => null;

	[DefaultSerialization("Name")]
	[StorageVersion("3.5.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	public ICFCText Name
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

	[DefaultSerialization("Description")]
	[StorageVersion("3.5.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	public ICFCText Description
	{
		get
		{
			//IL_000c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Expected O, but got Unknown
			return (ICFCText)_texts[1];
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (_texts.Count == 0)
			{
				_texts.Add((ICFCItem)(object)new CFCText());
				_texts.Add((ICFCItem)(object)value);
			}
			else if (_texts.Count == 1)
			{
				_texts.Add((ICFCItem)(object)value);
			}
			else
			{
				_texts[1] = (ICFCItem)(object)value;
			}
		}
	}

	public int MarginWidth
	{
		get
		{
			return _marginWidth;
		}
		set
		{
			//IL_002a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0034: Expected O, but got Unknown
			if (value != _marginWidth)
			{
				int marginWidth = _marginWidth;
				_marginWidth = value;
				OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "MarginWidth", (object)marginWidth, (object)value));
			}
		}
	}

	public CFCPage()
	{
		_texts = (ICFCItemList)(object)new CFCItemList();
		_texts.Owner = this;
		Name = (ICFCText)(object)new CFCText();
		Description = (ICFCText)(object)new CFCText();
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

	public override void Accept(ICFCItemVisitor visitor)
	{
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		if (visitor == null)
		{
			throw new ArgumentNullException("visitor");
		}
		if (!(visitor is ICFCItemVisitor2))
		{
			throw new ArgumentException("You need an ICFCItemVisitor2 in order to visit ICFCPage instances.");
		}
		((ICFCItemVisitor2)visitor).Visit((ICFCPage)(object)this);
	}
}
