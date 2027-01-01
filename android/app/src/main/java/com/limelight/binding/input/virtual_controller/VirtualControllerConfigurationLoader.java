/**
 * Created by Karim Mreisi.
 */

package com.limelight.binding.input.virtual_controller;

import android.content.Context;
import android.preference.PreferenceManager;

import com.limelight.nvstream.input.ControllerPacket;
import com.limelight.preferences.PreferenceConfiguration;

import volantis.Distribucion;

public class VirtualControllerConfigurationLoader {
    private static DigitalPad createDigitalPad(
            final VirtualController controller,
            final Context context) {

        DigitalPad digitalPad = new DigitalPad(controller, context);
        digitalPad.addDigitalPadListener(new DigitalPad.DigitalPadListener() {
            @Override
            public void onDirectionChange(int direction) {
                VirtualController.ControllerInputContext inputContext =
                        controller.getControllerInputContext();

                if ((direction & DigitalPad.DIGITAL_PAD_DIRECTION_LEFT) != 0) {
                    inputContext.inputMap |= ControllerPacket.LEFT_FLAG;
                }
                else {
                    inputContext.inputMap &= ~ControllerPacket.LEFT_FLAG;
                }
                if ((direction & DigitalPad.DIGITAL_PAD_DIRECTION_RIGHT) != 0) {
                    inputContext.inputMap |= ControllerPacket.RIGHT_FLAG;
                }
                else {
                    inputContext.inputMap &= ~ControllerPacket.RIGHT_FLAG;
                }
                if ((direction & DigitalPad.DIGITAL_PAD_DIRECTION_UP) != 0) {
                    inputContext.inputMap |= ControllerPacket.UP_FLAG;
                }
                else {
                    inputContext.inputMap &= ~ControllerPacket.UP_FLAG;
                }
                if ((direction & DigitalPad.DIGITAL_PAD_DIRECTION_DOWN) != 0) {
                    inputContext.inputMap |= ControllerPacket.DOWN_FLAG;
                }
                else {
                    inputContext.inputMap &= ~ControllerPacket.DOWN_FLAG;
                }

                controller.sendControllerInputContext();
            }
        });

        return digitalPad;
    }

    private static DigitalButton createDigitalButton(
            final int elementId,
            final int keyShort,
            final int keyLong,
            final int layer,
            final VirtualController controller,
            final Context context) {
        DigitalButton button = new DigitalButton(controller, elementId, layer, context);

        button.addDigitalButtonListener(new DigitalButton.DigitalButtonListener() {
            @Override
            public void onClick() {
                VirtualController.ControllerInputContext inputContext =
                        controller.getControllerInputContext();
                inputContext.inputMap |= keyShort;

                controller.sendControllerInputContext();
            }

            @Override
            public void onLongClick() {
                VirtualController.ControllerInputContext inputContext =
                        controller.getControllerInputContext();
                inputContext.inputMap |= keyLong;

                controller.sendControllerInputContext();
            }

            @Override
            public void onRelease() {
                VirtualController.ControllerInputContext inputContext =
                        controller.getControllerInputContext();
                inputContext.inputMap &= ~keyShort;
                inputContext.inputMap &= ~keyLong;

                controller.sendControllerInputContext();
            }
        });

        return button;
    }

    private static DigitalButton createLeftTrigger(
            final int layer,
            final VirtualController controller,
            final Context context) {
        LeftTrigger button = new LeftTrigger(controller, layer, context);
        return button;
    }

    private static DigitalButton createRightTrigger(
            final int layer,
            final VirtualController controller,
            final Context context) {
        RightTrigger button = new RightTrigger(controller, layer, context);
        return button;
    }

    private static AnalogStick createLeftStick(
            final VirtualController controller,
            final Context context) {
        return new LeftAnalogStick(controller, context);
    }

    private static AnalogStick createRightStick(
            final VirtualController controller,
            final Context context) {
        return new RightAnalogStick(controller, context);
    }


    /** Coloca la distribución elegida en un marco de ese tamaño. */
    public static void createLayout(final VirtualController controller, final Context context, int width, int height) {
        PreferenceConfiguration config = PreferenceConfiguration.readPreferences(context);
        float u = Distribucion.unidad(width, height);

        for (Distribucion.Pieza p : Distribucion.actual(PreferenceManager.getDefaultSharedPreferences(context)).piezas) {
            int size = Math.round(p.diametro() * u);
            controller.addElement(createElement(p.id, config.flipFaceButtons, controller, context),
                    Math.round(p.desdeIzquierda(width / u) * u - size / 2f),
                    Math.round(height - p.desdeAbajo() * u - size / 2f),
                    size, size);
        }

        controller.setOpacity(config.oscOpacity);
    }

    private static VirtualControllerElement createElement(int id, boolean flip, VirtualController controller, Context context) {
        switch (id) {
            case VirtualControllerElement.EID_DPAD: return createDigitalPad(controller, context);
            case VirtualControllerElement.EID_LS: return createLeftStick(controller, context);
            case VirtualControllerElement.EID_RS: return createRightStick(controller, context);
            case VirtualControllerElement.EID_LT: return createLeftTrigger(1, controller, context);
            case VirtualControllerElement.EID_RT: return createRightTrigger(1, controller, context);
            case VirtualControllerElement.EID_A: return face(id, flip ? VirtualControllerElement.EID_B : id, controller, context);
            case VirtualControllerElement.EID_B: return face(id, flip ? VirtualControllerElement.EID_A : id, controller, context);
            case VirtualControllerElement.EID_X: return face(id, flip ? VirtualControllerElement.EID_Y : id, controller, context);
            case VirtualControllerElement.EID_Y: return face(id, flip ? VirtualControllerElement.EID_X : id, controller, context);
            case VirtualControllerElement.EID_LB: return createDigitalButton(id, ControllerPacket.LB_FLAG, 0, 1, controller, context);
            case VirtualControllerElement.EID_RB: return createDigitalButton(id, ControllerPacket.RB_FLAG, 0, 1, controller, context);
            case VirtualControllerElement.EID_LSB: return createDigitalButton(id, ControllerPacket.LS_CLK_FLAG, 0, 1, controller, context);
            case VirtualControllerElement.EID_RSB: return createDigitalButton(id, ControllerPacket.RS_CLK_FLAG, 0, 1, controller, context);
            case VirtualControllerElement.EID_BACK: return createDigitalButton(id, ControllerPacket.BACK_FLAG, 0, 2, controller, context);
            case VirtualControllerElement.EID_START: return createDigitalButton(id, ControllerPacket.PLAY_FLAG, 0, 3, controller, context);
            default: return createDigitalButton(id, ControllerPacket.SPECIAL_BUTTON_FLAG, 0, 1, controller, context);
        }
    }

    private static DigitalButton face(int id, int sends, VirtualController controller, Context context) {
        int flag = sends == VirtualControllerElement.EID_A ? ControllerPacket.A_FLAG :
                sends == VirtualControllerElement.EID_B ? ControllerPacket.B_FLAG :
                sends == VirtualControllerElement.EID_X ? ControllerPacket.X_FLAG : ControllerPacket.Y_FLAG;
        DigitalButton button = createDigitalButton(id, flag, 0, 1, controller, context);
        button.setDibujado(sends);
        return button;
    }
}
