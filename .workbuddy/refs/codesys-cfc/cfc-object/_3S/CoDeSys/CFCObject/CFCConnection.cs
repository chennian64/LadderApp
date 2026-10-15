using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{5AE2E111-ECFF-4a21-B647-2D4DA63F8DB7}")]
[StorageVersion("3.3.0.0")]
public class CFCConnection : AbstractCFCItem, ICFCConnection, ICFCItem, IGenericObject, IArchivable, ICloneable, IComparable
{
	[DefaultSerialization("SourcePinId")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private long _nSourcePinId;

	[DefaultSerialization("DestPinId")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private long _nDestPinId;

	public ICFCPin DestinationPin
	{
		get
		{
			ICFCImplementationObject @object = base.Object;
			if (@object == null)
			{
				return null;
			}
			ICFCItem obj = @object.Find(_nDestPinId);
			return (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		}
		set
		{
			//IL_002c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0036: Expected O, but got Unknown
			if (value != DestinationPin)
			{
				ICFCPin destinationPin = DestinationPin;
				_nDestPinId = ((value != null) ? ((ICFCItem)value).Id : (-1));
				OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "DestinationPin", (object)destinationPin, (object)value));
			}
		}
	}

	public ICFCPin SourcePin
	{
		get
		{
			ICFCImplementationObject @object = base.Object;
			if (@object == null)
			{
				return null;
			}
			ICFCItem obj = @object.Find(_nSourcePinId);
			return (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		}
		set
		{
			//IL_002c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0036: Expected O, but got Unknown
			if (value != SourcePin)
			{
				ICFCPin sourcePin = SourcePin;
				_nSourcePinId = ((value != null) ? ((ICFCItem)value).Id : (-1));
				OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "SourcePin", (object)sourcePin, (object)value));
			}
		}
	}

	public long SourcePinId => _nSourcePinId;

	public long DestinationPinId => _nDestPinId;

	public override string Declarations => null;

	public override string Statements => null;

	public override string StatementsNoErrors => null;

	public override string FullStatementsNotImplicit
	{
		get
		{
			//IL_0051: Unknown result type (might be due to invalid IL or missing references)
			ICFCPin sourcePin = SourcePin;
			ICFCElement val = null;
			string result = null;
			if (sourcePin != null && ((ICFCItem)sourcePin).OwningList != null)
			{
				object owner = ((ICFCItem)sourcePin).OwningList.Owner;
				val = (ICFCElement)((owner is ICFCElement) ? owner : null);
			}
			if (val != null && val.Outputs != null)
			{
				for (int i = 0; i < val.Outputs.Count; i++)
				{
					if (val.Outputs[i] == sourcePin)
					{
						result = ((val is ICFCItem5) ? ((ICFCItem5)val).FullStatementsNotImplicit : null);
					}
				}
			}
			return result;
		}
	}

	public override string PragmaStatements => null;

	public override bool HasExecutionOrder => false;

	public override IInputAssistantCategory[] InputAssistantCategories => null;

	public override void Accept(ICFCItemVisitor visitor)
	{
		if (visitor == null)
		{
			throw new ArgumentNullException("visitor");
		}
		visitor.Visit((ICFCConnection)(object)this);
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

	public override string GetContentString(ref short nOffset, ref int nLength, bool bWord)
	{
		return null;
	}

	public override string GetExpression(int nIndex)
	{
		if (nIndex == 0)
		{
			ICFCPin sourcePin = SourcePin;
			ICFCElement val = null;
			if (sourcePin != null && ((ICFCItem)sourcePin).OwningList != null)
			{
				object owner = ((ICFCItem)sourcePin).OwningList.Owner;
				val = (ICFCElement)((owner is ICFCElement) ? owner : null);
			}
			if (val != null && val.Outputs != null)
			{
				for (int i = 0; i < val.Outputs.Count; i++)
				{
					if (val.Outputs[i] == sourcePin)
					{
						string expression = ((ICFCItem)val).GetExpression(i);
						if (expression != null && !expression.StartsWith("{p") && APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)4, (ushort)0))
						{
							return "{p " + DestinationPinId + "}" + expression;
						}
						return expression;
					}
				}
			}
		}
		return null;
	}

	public override IExpression GetExpression(ICFCLanguageModelBuilder builder, int index)
	{
		if (index == 0)
		{
			ICFCPin sourcePin = SourcePin;
			ICFCElement val = null;
			if (sourcePin != null && ((ICFCItem)sourcePin).OwningList != null)
			{
				object owner = ((ICFCItem)sourcePin).OwningList.Owner;
				val = (ICFCElement)((owner is ICFCElement) ? owner : null);
			}
			if (val != null && val.Outputs != null)
			{
				for (int i = 0; i < val.Outputs.Count; i++)
				{
					if (val.Outputs[i] == sourcePin)
					{
						return builder.GetExpressionForItem((ICFCItem)(object)val, i);
					}
				}
			}
		}
		return null;
	}

	public override bool IsExpressionAnImplicitVariable(ICFCLanguageModelBuilder builder, int index)
	{
		if (index == 0)
		{
			ICFCPin sourcePin = SourcePin;
			ICFCElement val = null;
			if (sourcePin != null && ((ICFCItem)sourcePin).OwningList != null)
			{
				object owner = ((ICFCItem)sourcePin).OwningList.Owner;
				val = (ICFCElement)((owner is ICFCElement) ? owner : null);
			}
			if (val != null && val.Outputs != null)
			{
				for (int i = 0; i < val.Outputs.Count; i++)
				{
					if (val.Outputs[i] == sourcePin)
					{
						return builder.IsExpressionForItemAnImplicitVariable((ICFCItem)(object)val, i);
					}
				}
			}
		}
		return false;
	}
}
