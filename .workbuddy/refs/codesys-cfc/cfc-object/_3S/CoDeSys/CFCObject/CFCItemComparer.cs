using System;
using System.Reflection;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{5564174A-90B5-40A8-A282-651885BB8E31}")]
public class CFCItemComparer : ICFCItemComparer, IDiffComparer
{
	private ICFCImplementationObject _leftImplObj;

	private ICFCImplementationObject _rightImplObj;

	public bool Equals(object leftItem, object rightItem, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties)
	{
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0044: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Expected O, but got Unknown
		//IL_004f: Expected O, but got Unknown
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0065: Unknown result type (might be due to invalid IL or missing references)
		//IL_00bb: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cc: Expected O, but got Unknown
		//IL_00cc: Expected O, but got Unknown
		//IL_0094: Unknown result type (might be due to invalid IL or missing references)
		//IL_009a: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a6: Expected O, but got Unknown
		//IL_00a6: Expected O, but got Unknown
		//IL_00d7: Unknown result type (might be due to invalid IL or missing references)
		//IL_00dd: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e8: Expected O, but got Unknown
		//IL_00e8: Expected O, but got Unknown
		ICFCItem val = (ICFCItem)((leftItem is ICFCItem) ? leftItem : null);
		ICFCItem val2 = (ICFCItem)((rightItem is ICFCItem) ? rightItem : null);
		if (val == null || val2 == null)
		{
			throw new Exception("not CFCItems");
		}
		if (leftItem.GetType() != rightItem.GetType())
		{
			return false;
		}
		if (val is ICFCPin)
		{
			return Equals((ICFCPin)val, (ICFCPin)val2, bIgnoreWhitespace);
		}
		if (val is ICFCText)
		{
			return TextsEqual(((ICFCText)val).Text, ((ICFCText)val2).Text, bIgnoreWhitespace);
		}
		if (val is ICFCElement)
		{
			if ((val is CFCCommentElement && !bIgnoreComments) || !(val is CFCCommentElement))
			{
				return Equals((ICFCElement)val, (ICFCElement)val2, bIgnoreWhitespace, bCheckExecutionOrder: false);
			}
		}
		else
		{
			if (val is ICFCPage)
			{
				return true;
			}
			if (val is ICFCParameter)
			{
				return Equals((ICFCParameter)val, (ICFCParameter)val2, bIgnoreWhitespace);
			}
			if (val is ICFCConnection)
			{
				return Equals((ICFCConnection)val, (ICFCConnection)val2, bIgnoreWhitespace);
			}
		}
		return true;
	}

	public int GetHashCode(object item, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties)
	{
		return 0;
	}

	private bool Equals(ICFCElement leftElement, ICFCElement rightElement, bool bIgnoreWhitespace, bool bCheckExecutionOrder)
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_0099: Unknown result type (might be due to invalid IL or missing references)
		//IL_009f: Unknown result type (might be due to invalid IL or missing references)
		if (leftElement.EnEno != rightElement.EnEno)
		{
			return false;
		}
		if (leftElement.HasEnEno != rightElement.HasEnEno)
		{
			return false;
		}
		if (leftElement.KindOfCall != rightElement.KindOfCall)
		{
			return false;
		}
		if (leftElement.MaxInputPinCount != rightElement.MaxInputPinCount)
		{
			return false;
		}
		if (leftElement.MaxOutputPinCount != rightElement.MaxOutputPinCount)
		{
			return false;
		}
		if (leftElement.MinInputPinCount != rightElement.MinInputPinCount)
		{
			return false;
		}
		if (leftElement.MinOutputPinCount != rightElement.MinOutputPinCount)
		{
			return false;
		}
		ICFCElement2 val = (ICFCElement2)(object)((leftElement is ICFCElement2) ? leftElement : null);
		ICFCElement2 val2 = (ICFCElement2)(object)((rightElement is ICFCElement2) ? rightElement : null);
		if ((val != null && val2 == null) || (val == null && val2 != null) || (val == null && val2 == null))
		{
			return false;
		}
		if (val != null && val2 != null && val.PageArea != val2.PageArea)
		{
			return false;
		}
		if ((leftElement.Inputs != null && rightElement.Inputs == null) || (leftElement.Inputs == null && rightElement.Inputs != null))
		{
			return false;
		}
		if (leftElement.Inputs != null)
		{
			if (leftElement.Inputs.Count != rightElement.Inputs.Count)
			{
				return false;
			}
			for (int i = 0; i < leftElement.Inputs.Count; i++)
			{
				object leftPin = (object)/*isinst with value type is only supported in some contexts*/;
				ICFCItem obj = rightElement.Inputs[i];
				if (!Equals((ICFCPin)leftPin, (ICFCPin)(object)((obj is ICFCPin) ? obj : null), bIgnoreWhitespace))
				{
					return false;
				}
			}
		}
		if ((leftElement.Outputs != null && rightElement.Outputs == null) || (leftElement.Outputs == null && rightElement.Outputs != null))
		{
			return false;
		}
		if (leftElement.Outputs != null)
		{
			if (leftElement.Outputs.Count != rightElement.Outputs.Count)
			{
				return false;
			}
			for (int j = 0; j < leftElement.Outputs.Count; j++)
			{
				object leftPin2 = (object)/*isinst with value type is only supported in some contexts*/;
				ICFCItem obj2 = rightElement.Outputs[j];
				if (!Equals((ICFCPin)leftPin2, (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null), bIgnoreWhitespace))
				{
					return false;
				}
			}
		}
		if ((leftElement.Texts != null && rightElement.Texts == null) || (leftElement.Texts == null && rightElement.Texts != null))
		{
			return false;
		}
		if (leftElement.Texts != null)
		{
			if (leftElement.Texts.Count != rightElement.Texts.Count)
			{
				return false;
			}
			for (int k = 0; k < leftElement.Texts.Count; k++)
			{
				string text = ((ICFCText)/*isinst with value type is only supported in some contexts*/).Text;
				ICFCItem obj3 = rightElement.Texts[k];
				if (!TextsEqual(text, ((ICFCText)((obj3 is ICFCText) ? obj3 : null)).Text, bIgnoreWhitespace))
				{
					return false;
				}
			}
		}
		if ((leftElement.Parameters != null && rightElement.Parameters == null) || (leftElement.Parameters == null && rightElement.Parameters != null))
		{
			return false;
		}
		if (leftElement.Parameters != null)
		{
			if (leftElement.Parameters.Count != rightElement.Parameters.Count)
			{
				return false;
			}
			for (int l = 0; l < leftElement.Parameters.Count; l++)
			{
				object leftParameter = (object)/*isinst with value type is only supported in some contexts*/;
				ICFCItem obj4 = rightElement.Parameters[l];
				if (!Equals((ICFCParameter)leftParameter, (ICFCParameter)(object)((obj4 is ICFCParameter) ? obj4 : null), bIgnoreWhitespace))
				{
					return false;
				}
			}
		}
		if (bCheckExecutionOrder && ExecutionOrderChanged(leftElement, rightElement))
		{
			return false;
		}
		if ((leftElement.Items != null && rightElement.Items == null) || (leftElement.Items == null && rightElement.Items != null))
		{
			return false;
		}
		if (leftElement.Items != null)
		{
			if (leftElement.Items.Count != rightElement.Items.Count)
			{
				return false;
			}
			for (int m = 0; m < leftElement.Items.Count; m++)
			{
				if (!Equals(leftElement.Items[m], rightElement.Items[m], bIgnoreWhitespace, bIgnoreComments: false, bIgnoreProperties: false))
				{
					return false;
				}
			}
		}
		return true;
	}

	private bool ExecutionOrderChanged(ICFCElement leftElement, ICFCElement rightElement)
	{
		if (_leftImplObj != null && _rightImplObj != null && _leftImplObj.GetExecutionOrder((ICFCItem)(object)leftElement) != _rightImplObj.GetExecutionOrder((ICFCItem)(object)rightElement))
		{
			return true;
		}
		return false;
	}

	private bool Equals(ICFCPin leftPin, ICFCPin rightPin, bool bIgnoreWhitespace)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_0069: Unknown result type (might be due to invalid IL or missing references)
		//IL_006f: Unknown result type (might be due to invalid IL or missing references)
		if (leftPin.Direction != rightPin.Direction)
		{
			return false;
		}
		if (leftPin.Negated != rightPin.Negated)
		{
			return false;
		}
		if (leftPin.HasSetReset != rightPin.HasSetReset)
		{
			return false;
		}
		if (leftPin.SetReset != rightPin.SetReset)
		{
			return false;
		}
		ICFCPin2 val = (ICFCPin2)(object)((leftPin is ICFCPin2) ? leftPin : null);
		ICFCPin2 val2 = (ICFCPin2)(object)((rightPin is ICFCPin2) ? rightPin : null);
		if ((val != null && val2 == null) || (val == null && val2 != null) || (val == null && val2 == null))
		{
			return false;
		}
		if (val != null && val2 != null && val.SetResetRef != val2.SetResetRef)
		{
			return false;
		}
		return true;
	}

	private bool Equals(ICFCText leftText, ICFCText rightText, bool bIgnoreWhitespace)
	{
		PropertyInfo[] properties = ((object)leftText).GetType().GetProperties(BindingFlags.DeclaredOnly);
		if (!ProcessProperties(properties, leftText, rightText, bIgnoreWhitespace))
		{
			return false;
		}
		return true;
	}

	private bool ProcessProperties(PropertyInfo[] propertyInfos, object leftObj, object rightObj, bool bIgnoreWhitespace)
	{
		foreach (PropertyInfo propertyInfo in propertyInfos)
		{
			if (propertyInfo.PropertyType == typeof(string))
			{
				if (!TextsEqual(propertyInfo.GetValue(leftObj, null).ToString(), propertyInfo.GetValue(rightObj, null).ToString(), bIgnoreWhitespace))
				{
					return false;
				}
			}
			else if (!Equals(propertyInfo.GetValue(leftObj, null), propertyInfo.GetValue(rightObj, null), bIgnoreWhitespace))
			{
				return false;
			}
		}
		return true;
	}

	private bool Equals(ICFCParameter leftParameter, ICFCParameter rightParameter, bool bIgnoreWhitespace)
	{
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0051: Unknown result type (might be due to invalid IL or missing references)
		//IL_0065: Unknown result type (might be due to invalid IL or missing references)
		//IL_006a: Unknown result type (might be due to invalid IL or missing references)
		if (!TextsEqual(leftParameter.Identifier, rightParameter.Identifier, bIgnoreWhitespace))
		{
			return false;
		}
		if (!TextsEqual(leftParameter.InitialValue, rightParameter.InitialValue, bIgnoreWhitespace))
		{
			return false;
		}
		if (!TextsEqual(leftParameter.Value, rightParameter.Value, bIgnoreWhitespace))
		{
			return false;
		}
		TypeClass @class = leftParameter.Type.Class;
		string stLeft = ((object)(TypeClass)(ref @class)).ToString();
		@class = rightParameter.Type.Class;
		if (!TextsEqual(stLeft, ((object)(TypeClass)(ref @class)).ToString(), bIgnoreWhitespace))
		{
			return false;
		}
		return true;
	}

	private bool Equals(ICFCPage leftPage, ICFCPage rightPage, bool bIgnoreWhitespace)
	{
		if (!TextsEqual(leftPage.Name.Text, rightPage.Name.Text, bIgnoreWhitespace))
		{
			return false;
		}
		if (!TextsEqual(leftPage.Description.Text, rightPage.Description.Text, bIgnoreWhitespace))
		{
			return false;
		}
		return true;
	}

	private bool Equals(ICFCConnection leftConnection, ICFCConnection rightConnection, bool bIgnoreWhitespace)
	{
		if (leftConnection.SourcePin != null && rightConnection.SourcePin != null && leftConnection.DestinationPin != null && rightConnection.DestinationPin != null)
		{
			object leftObj = (object)/*isinst with value type is only supported in some contexts*/;
			object owner = ((ICFCItem)rightConnection.SourcePin).OwningList.Owner;
			if (!Equals(leftObj, (owner is ICFCElement) ? owner : null, bIgnoreWhitespace))
			{
				return false;
			}
			object leftObj2 = (object)/*isinst with value type is only supported in some contexts*/;
			object owner2 = ((ICFCItem)rightConnection.DestinationPin).OwningList.Owner;
			if (!Equals(leftObj2, (owner2 is ICFCElement) ? owner2 : null, bIgnoreWhitespace))
			{
				return false;
			}
			return true;
		}
		return false;
	}

	private bool Equals(object leftObj, object rightObject, bool bIgnoreWhitespace)
	{
		return leftObj.Equals(rightObject);
	}

	private bool TextsEqual(string stLeft, string stRight, bool bIgnoreWhitespace)
	{
		if ((string.IsNullOrEmpty(stLeft) && !string.IsNullOrEmpty(stRight)) || (!string.IsNullOrEmpty(stLeft) && string.IsNullOrEmpty(stRight)))
		{
			return false;
		}
		if (stLeft == null && stRight == null)
		{
			return true;
		}
		if ((stLeft == null && stRight != null) || (stLeft != null && stRight == null))
		{
			return false;
		}
		if (stLeft.Trim() != stRight.Trim())
		{
			return false;
		}
		if (stLeft != stRight && !bIgnoreWhitespace)
		{
			return false;
		}
		return true;
	}

	public void Initialize(ICFCImplementationObject implObjLeft, ICFCImplementationObject implObjRight)
	{
		_leftImplObj = implObjLeft;
		_rightImplObj = implObjRight;
	}

	public bool OnlyExecutionOrderChanged(ICFCElement leftElement, ICFCElement rightElement, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties)
	{
		if (leftElement == null || rightElement == null)
		{
			return false;
		}
		if (Equals(leftElement, rightElement, bIgnoreWhitespace, bCheckExecutionOrder: false) && ExecutionOrderChanged(leftElement, rightElement))
		{
			return true;
		}
		return false;
	}
}
