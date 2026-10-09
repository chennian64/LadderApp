using System.Reflection;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls.MessageBoxes;

public abstract class DisplayMessage
{
	private static string s_stCaption;

	public static string Caption
	{
		get
		{
			if (s_stCaption == null)
			{
				try
				{
					s_stCaption = Assembly.GetEntryAssembly().GetName(copiedName: false).Name;
				}
				catch
				{
					s_stCaption = string.Empty;
				}
			}
			return s_stCaption;
		}
		set
		{
			s_stCaption = value;
		}
	}

	public static void Error(string stMessage)
	{
		MessageBox.Show(Form.ActiveForm, stMessage, Caption, MessageBoxButtons.OK, MessageBoxIcon.Hand);
	}

	public static void Information(string stMessage)
	{
		MessageBox.Show(Form.ActiveForm, stMessage, Caption, MessageBoxButtons.OK, MessageBoxIcon.Asterisk);
	}

	public static DialogResult Question(string stMessage, MessageBoxButtons buttons)
	{
		return MessageBox.Show(Form.ActiveForm, stMessage, Caption, buttons, MessageBoxIcon.Question);
	}

	public static DialogResult Question(string stMessage, MessageBoxButtons buttons, MessageBoxDefaultButton defaultButton)
	{
		return MessageBox.Show(Form.ActiveForm, stMessage, Caption, buttons, MessageBoxIcon.Question, defaultButton);
	}

	public static void Warning(string stMessage)
	{
		MessageBox.Show(Form.ActiveForm, stMessage, Caption, MessageBoxButtons.OK, MessageBoxIcon.Exclamation);
	}
}
