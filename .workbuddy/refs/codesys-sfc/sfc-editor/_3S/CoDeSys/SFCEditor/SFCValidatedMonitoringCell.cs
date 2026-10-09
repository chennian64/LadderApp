using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;

namespace _3S.CoDeSys.SFCEditor;

public abstract class SFCValidatedMonitoringCell : SFCMonitoringCell
{
	private IOnlineVarRef _onlinevarrefValid;

	public IOnlineVarRef OnlineVarRefValid
	{
		get
		{
			return _onlinevarrefValid;
		}
		set
		{
			_onlinevarrefValid = value;
		}
	}

	protected Color InvalidSelectionColor => ControlPaint.Light(ControlPaint.Dark(OnlineInvalidColor));

	protected bool OnlineValueIsInvalid
	{
		get
		{
			//IL_000e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0013: Unknown result type (might be due to invalid IL or missing references)
			//IL_0014: Unknown result type (might be due to invalid IL or missing references)
			//IL_0027: Unknown result type (might be due to invalid IL or missing references)
			//IL_002c: Unknown result type (might be due to invalid IL or missing references)
			//IL_002d: Unknown result type (might be due to invalid IL or missing references)
			if (_onlinevarrefValid != null)
			{
				VarRefState state = _onlinevarrefValid.State;
				if ((int)state == 0)
				{
					TypeClass @class = ((IType)_onlinevarrefValid.Expression.Type).Class;
					if ((int)@class == 0)
					{
						return !(bool)_onlinevarrefValid.Value;
					}
				}
			}
			return false;
		}
	}

	protected Color OnlineInvalidColor => SFCGfxAdapter.OnlineInvalidColor;

	public SFCValidatedMonitoringCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}
}
